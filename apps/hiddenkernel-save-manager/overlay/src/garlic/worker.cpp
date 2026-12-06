// Garlic Save Companion - serialized Garlic API worker.
// Copyright (C) 2026 SvenGDK
// SPDX-License-Identifier: GPL-3.0-or-later

#include "garlic/worker.hpp"

#include "garlic/client.hpp"
#include "garlic/hkl_saves.hpp"
#include "garlic/hkl_stream.hpp"
#include "core/save_file.hpp"
#include "platform/ps5/system.hpp"

#include <pthread.h>

#if !defined(__linux__)
extern "C" int sceNetInit(void);
extern "C" int sceNetPoolCreate(const char *name, int size, int flags);
extern "C" int sceNetPoolDestroy(int pool_id);
#endif

namespace garlic
{
namespace
{

#if !defined(__linux__)
std::once_flag network_once;
int network_pool = -1;
int network_init_result = 0;
#endif

bool initialize_network(std::string *error)
{
#if defined(__linux__)
    (void)error;
    return true;
#else
    std::call_once(network_once,
                   []
                   {
                       network_init_result = sceNetInit();
                       if (network_init_result == 0)
                           network_pool = sceNetPoolCreate("garlic_ui_net", 128 * 1024, 0);
                   });
    if (network_init_result != 0)
    {
        *error = "sceNetInit failed with error " + std::to_string(network_init_result);
        return false;
    }
    if (network_pool < 0)
    {
        *error = "sceNetPoolCreate failed with error " + std::to_string(network_pool);
        return false;
    }
    return true;
#endif
}

void shutdown_network()
{
#if !defined(__linux__)
    if (network_pool >= 0)
    {
        (void)sceNetPoolDestroy(network_pool);
        network_pool = -1;
    }
#endif
}

constexpr const char *kPayloadPath = "/app0/strings/payloads/garlic-savemgr.elf";

Result failure(JobType type, const std::string &message)
{
    Result result;
    result.type = type;
    result.error = message;
    return result;
}

bool successful(const HttpResponse &response, std::string *error)
{
    if (!response.error.empty())
    {
        *error = response.error;
        return false;
    }
    if (response.status < 200 || response.status >= 300)
    {
        *error = "Garlic returned HTTP " + std::to_string(response.status);
        return false;
    }
    return true;
}


hkl::Archive backup_archive(const Save &save, int usb, const hkl::Progress& progress)
{
    if (save.usb || save.index < 0 || !hkl::uid_valid(save.uid) || usb < -1 || usb > 7)
        return {false, {}, "Partida o destino de copia no validos"};
    std::string root = "/data/HiddenKernel-Saves";
    if (usb >= 0)
    {
        const auto drives = get("/api/usb_list");
        std::vector<int> available;
        std::string error;
        if (!successful(drives, &error) || !parse_usb_drives(drives.body, &available, &error) ||
            std::find(available.begin(), available.end(), usb) == available.end())
            return {false, {}, "El USB seleccionado ya no esta disponible"};
        const auto mount = "/mnt/usb" + std::to_string(usb);
        if (!hkl::real_directory(mount))
            return {false, {}, "No se puede acceder al USB"};
        root = mount + "/HiddenKernel-Saves";
    }
    const auto path = "/api/cloud/package?idx=" + std::to_string(save.index);
    return hkl::store_stream_archive(root, save, [&](const hkl::Writer& write, std::string& error) {
        return stream_zip(path, write, error);
    }, progress);
}

} // namespace

Worker::Worker(Hooks hooks) : hooks_(std::move(hooks))
{
    joined_ = true;
    metadata_joined_ = true;
    pthread_attr_t attributes;
    if (pthread_attr_init(&attributes) != 0)
        return;
    (void)pthread_attr_setstacksize(&attributes, 1u << 20);
    if (pthread_create(
            &thread_, &attributes,
            [](void *arg) -> void *
            {
                static_cast<Worker *>(arg)->run();
                return nullptr;
            },
            this) == 0)
        joined_ = false;
    if (pthread_create(
            &metadata_thread_, &attributes,
            [](void *arg) -> void *
            {
                static_cast<Worker *>(arg)->run_metadata();
                return nullptr;
            },
            this) == 0)
        metadata_joined_ = false;
    (void)pthread_attr_destroy(&attributes);
}

Worker::~Worker()
{
    stop();
}

bool Worker::start(const Job &job)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (job.type == JobType::load_icon && !job.mounted_icon)
    {
        if (stopping_ || metadata_joined_)
            return false;
        metadata_jobs_.push_back(job);
        metadata_wake_.notify_one();
        return true;
    }
    if (stopping_ || joined_ || active_ || !jobs_.empty())
        return false;
    progress_ = {"Preparando operacion", 0};
    jobs_.push_back(job);
    wake_.notify_one();
    return true;
}

bool Worker::try_result(Result *out)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (results_.empty())
        return false;
    *out = std::move(results_.front());
    results_.pop_front();
    return true;
}

bool Worker::busy() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return active_ || !jobs_.empty();
}

ProgressState Worker::progress() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return progress_;
}

void Worker::report_progress(const std::string& phase, std::uint64_t bytes)
{
    std::lock_guard<std::mutex> lock(mutex_);
    progress_ = {phase, bytes};
}

void Worker::stop()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (joined_ && metadata_joined_)
            return;
        stopping_ = true;
        wake_.notify_all();
        metadata_wake_.notify_all();
    }
    if (!joined_)
        pthread_join(thread_, nullptr);
    if (!metadata_joined_)
        pthread_join(metadata_thread_, nullptr);
    joined_ = true;
    metadata_joined_ = true;
    shutdown_network();
}

void Worker::run()
{
    for (;;)
    {
        Job job;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [&] { return stopping_ || !jobs_.empty(); });
            if (stopping_)
                break;
            job = jobs_.front();
            jobs_.pop_front();
            active_ = true;
        }

        Result result = execute(job);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            results_.push_back(std::move(result));
            active_ = false;
            progress_ = {};
        }
    }
    unmount_if_needed();
}

void Worker::run_metadata()
{
    for (;;)
    {
        Job job;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            metadata_wake_.wait(lock, [&] { return stopping_ || !metadata_jobs_.empty(); });
            if (stopping_)
                break;
            job = metadata_jobs_.front();
            metadata_jobs_.pop_front();
        }
        Result result;
        result.type = JobType::load_icon;
        result.title_id = job.title_id;
        result.save_name = job.save_name;
        if (!fetch_title_icon(job.title_id, &result.image, &result.error,job.account_id,job.save_name))
            hui::sys::log("[Garlic] metadata artwork unavailable for %s: %s", job.title_id.c_str(),
                          result.error.c_str());
        {
            std::lock_guard<std::mutex> lock(mutex_);
            results_.push_back(std::move(result));
        }
    }
}

Result Worker::execute(const Job &job)
{
    switch (job.type)
    {
    case JobType::startup:
        return startup();
    case JobType::refresh_saves:
        return saves(job.type, "Save list refreshed");
    case JobType::mount:
    {
        HttpResponse response = get(mount_path(job.index));
        std::string error;
        if (!successful(response, &error))
            return failure(job.type, error);
        Mount mount;
        if (!parse_mount(response.body, &mount, &error))
            return failure(job.type, error);
        mounted_by_app_ = true;
        Result result;
        result.type = job.type;
        result.mount = std::move(mount);
        result.files = result.mount.files;
        result.message = "Save mounted";
        return result;
    }
    case JobType::refresh_files:
        return files();
    case JobType::unmount:
    {
        HttpResponse response = get("/api/unmount");
        std::string error;
        if (!successful(response, &error) || !parse_operation(response.body, &error))
            return failure(job.type, error.empty() ? "Unmount failed" : error);
        mounted_by_app_ = false;
        Result result;
        result.type = job.type;
        result.message = "Save unmounted";
        return result;
    }
    case JobType::refresh_usb:
        return usb_drives();
    case JobType::usb_export:
        return export_usb(job);
    case JobType::load_icon:
        return icon(job);
    case JobType::prepare_import:
        return prepare_import();
    case JobType::import_save:
        return import_save(job);
    }
    return failure(job.type, "Unknown Garlic job");
}

Result Worker::startup()
{
    std::string network_error;
    if (!initialize_network(&network_error))
        return failure(JobType::startup, network_error);
    hui::sys::log("[Garlic] startup: network initialized");
    const auto now = [this] { return hooks_.now ? hooks_.now() : hui::sys::monotonic_us(); };
    const auto pause = [this](std::int64_t duration)
    {
        if (hooks_.sleep)
            hooks_.sleep(duration);
        else
            hui::sys::sleep_us(static_cast<uint32_t>(duration));
    };
    bool started = false;
    Status status;
    if (!healthy(&status))
    {
        hui::sys::log("[Garlic] startup: API unavailable; reading bundled ELF");
        std::string data;
        const bool read = hooks_.read ? hooks_.read(kPayloadPath, &data)
                                      : hui::save::read_file(kPayloadPath, &data);
        if (!read)
            return failure(JobType::startup, "Could not read the bundled Garlic payload");
        std::vector<std::uint8_t> bytes(data.begin(), data.end());
        std::string error;
        if (!valid_elf(bytes, &error))
            return failure(JobType::startup, error);
        hui::sys::log("[Garlic] startup: sending %zu bytes to 127.0.0.1:9021", bytes.size());
        const std::int64_t deadline = now() + 20'000'000;
        std::string last_error;
        while (!started && !healthy(&status) && now() < deadline)
        {
            const bool delivered =
                hooks_.deliver ? hooks_.deliver(bytes, &error) : send_payload(bytes, &error);
            if (delivered)
            {
                started = true;
                break;
            }
            last_error = error;
            hui::sys::log("[Garlic] startup: payload send failed: %s; waiting for loader",
                          error.c_str());
            pause(250'000);
        }
        if (!started && !healthy(&status))
        {
            if (last_error.empty())
                last_error = "Could not deliver the Garlic payload to 127.0.0.1:9021";
            return failure(JobType::startup, last_error);
        }
        if (started)
        {
            hui::sys::log("[Garlic] startup: payload sent; waiting for API on 8082");
            const std::int64_t api_deadline = now() + 20'000'000;
            while (!healthy(&status))
            {
                if (now() >= api_deadline)
                    return failure(JobType::startup,
                                   "Garlic was sent, but its API did not start on port 8082");
                pause(250'000);
            }
            hui::sys::log("[Garlic] startup: API is healthy");
        }
        else
        {
            hui::sys::log("[Garlic] startup: API became healthy; no duplicate payload sent");
        }
    }
    else
    {
        hui::sys::log("[Garlic] startup: reusing healthy API on 8082; no payload sent");
    }
    Result result = saves(JobType::startup, "Garlic is ready");
    if (!result.error.empty())
        return result;
    result.started_daemon = started;
    result.daemon_mounted = status.mounted;
    result.account_id = status.uid;
    HttpResponse users_response = get("/api/users");
    std::string error;
    if (!successful(users_response, &error) ||
        !parse_users(users_response.body, &result.users, &error))
        hui::sys::log("[Garlic] startup: account discovery failed: %s", error.c_str());
    return result;
}

Result Worker::saves(JobType type, const char *message)
{
    HttpResponse response = get("/api/saves");
    std::string error;
    if (!successful(response, &error))
        return failure(type, error);
    Result result;
    result.type = type;
    if (!parse_saves(response.body, &result.saves, &error))
        return failure(type, error);
    result.message = message;
    return result;
}

Result Worker::files()
{
    HttpResponse response = get("/api/files");
    std::string error;
    if (!successful(response, &error))
        return failure(JobType::refresh_files, error);
    Result result;
    result.type = JobType::refresh_files;
    if (!parse_files(response.body, &result.files, &error))
        return failure(result.type, error);
    result.message = "File list refreshed";
    return result;
}

Result Worker::usb_drives()
{
    Result result;
    result.type = JobType::refresh_usb;
    HttpResponse response = get("/api/usb_list");
    std::string error;
    if (!successful(response, &error) ||
        !parse_usb_drives(response.body, &result.usb_drives, &error))
        return failure(result.type, error.empty() ? "Could not check USB drives" : error);
    return result;
}

Result Worker::export_usb(const Job &job)
{
    // Fail closed after a report of disappearing console saves. The portable
    // Garlic endpoint must not be called until source preservation is proven.
    if (!job.archive_backup)
        return failure(job.type, "Copia portatil desactivada temporalmente: no se ha verificado que conserve la partida original.");
    if (!job.batch.empty())
    {
        Result result;
        result.type=job.type;
        result.title_id=job.title_id;
        result.batch_export=true;
        result.batch_total=static_cast<int>(job.batch.size());
        result.export_result.path=job.usb<0?"/data/HiddenKernel-Saves":"/mnt/usb"+std::to_string(job.usb)+"/HiddenKernel-Saves";
        result.export_result.copied=0;
        const auto initial=saves(job.type,"");
        const auto current=hkl::title_batch(initial.saves,job.title_id,job.account_id);
        if(!initial.error.empty() || current.size()!=job.batch.size() ||
           !std::equal(current.begin(),current.end(),job.batch.begin(),[](const Save& a,const Save& b){
               return a.path==b.path && a.save_name==b.save_name && a.type==b.type && a.uid==b.uid;
           }))
        {
            result.error="La lista del juego ha cambiado. Actualiza y vuelve a seleccionar todo.";
            return result;
        }
        // Only encrypted ZIP backups are enabled. Keep the portable safety lock.
        for(const auto& entry:job.batch)
        {
            report_progress("Copia "+std::to_string(result.batch_done+1)+"/"+std::to_string(result.batch_total));
            Job single=job;
            single.batch.clear();
            single.index=entry.index;
            single.source_path=entry.path;
            single.source_type=entry.type;
            single.save_name=entry.save_name;
            auto one=export_usb(single);
            if(!one.error.empty()||!one.backup_verified||!one.original_detected)
            {
                result.message=hkl::save_label(entry)+": "+(one.error.empty()?"Copia u original no confirmado":one.error);
                result.export_result.failed=1;
                break;
            }
            ++result.batch_done;
            result.export_result.copied=result.batch_done;
        }
        const auto final=saves(job.type,"");
        if(final.error.empty()){
            result.saves=final.saves;
            result.original_detected=std::all_of(job.batch.begin(),job.batch.end(),[&](const Save& entry){
                return hkl::original_present(final.saves,entry);
            });
        }
        result.export_result.ok=result.batch_done==result.batch_total&&result.original_detected;
        result.backup_verified=result.batch_done==result.batch_total;
        if(!result.export_result.ok&&result.message.empty())result.message="No se ha podido confirmar toda la copia o todos los originales.";
        return result;
    }
    report_progress("Comprobando usuario y partida");
    Status state;
    if (!healthy(&state))
        return failure(job.type, "No responde el servicio local Garlic. No se ha iniciado la copia.");
    if (state.mounted)
        return failure(job.type, "Hay una partida montada. Cierra el explorador antes de copiar.");
    auto fresh = saves(job.type, "");
    if (!fresh.error.empty())
        return failure(job.type, fresh.error);
    const auto *selected = hkl::source(fresh.saves, job.source_path, job.title_id, job.save_name,
                                       job.source_type, false, job.account_id);
    if (!selected || !hkl::uid_valid(job.account_id))
        return failure(job.type, "La partida o el usuario han cambiado. Actualiza la lista.");
    if (job.archive_backup)
    {
        const auto archive = backup_archive(*selected, job.usb, [this](const std::string& phase, std::uint64_t bytes) {
            report_progress(phase, bytes);
        });
        if (!archive.ok)
        {
            auto result = failure(job.type, archive.error);
            result.backup_path = archive.path;
            return result;
        }
        Result result;
        result.type = job.type;
        result.export_result.ok = true;
        result.export_result.copied = 1;
        result.export_result.path = archive.path;
        result.backup_path = archive.path;
        result.backup_verified = true;
        const auto after=saves(job.type,"");
        if(after.error.empty()){
            result.original_detected=hkl::original_present(after.saves,*selected);
            result.saves=after.saves;
        }
        result.message = "Copia ZIP escrita y verificada";
        return result;
    }
    if (job.export_kind != UsbExportKind::decrypted_save)
        return failure(job.type, "Esta version solo admite exportacion portatil individual.");
    if (job.usb < 0 || job.usb > 7)
        return failure(job.type, "USB no valido");
    report_progress("Comprobando unidad USB");
    const auto available = usb_drives();
    if (!available.error.empty() || std::find(available.usb_drives.begin(), available.usb_drives.end(), job.usb) == available.usb_drives.end())
        return failure(job.type, "El USB seleccionado no esta disponible. Conectalo y actualiza la lista.");
    const auto drive = "/mnt/usb" + std::to_string(job.usb) + "/";
    for (const auto &candidate : fresh.saves)
        if (candidate.usb && candidate.title_id == selected->title_id &&
            hkl::slot(candidate.save_name) == hkl::slot(selected->save_name) &&
            (candidate.path.empty() || candidate.path.starts_with(drive)))
            return failure(job.type, "Ya existe una copia portatil en ese USB. Usa otro USB o guarda un ZIP.");
    Status before_export;
    if (!healthy(&before_export) || before_export.mounted)
        return failure(job.type, "Estado del servicio cambiado. Cierra el montaje y actualiza la lista.");
    const std::string path = usb_export_path(job.export_kind, selected->index, job.title_id, job.usb);
    if (path.empty())
        return failure(job.type, "Invalid USB export request");
    report_progress("Garlic esta preparando la copia portatil USB");
    HttpResponse response = get(path, 15 * 60);
    Result result;
    result.type = job.type;
    result.portable_export = true;
    Status after_export;
    if (healthy(&after_export) && !after_export.mounted)
    {
        result.mount_released = true;
        mounted_by_app_ = false;
    }
    result.write_requested = true;
    result.title_id = job.title_id;
    result.save_name = job.save_name;
    std::string error;
    if (!successful(response, &error) ||
        !parse_usb_export(response.body, &result.export_result, &error))
    {
        result.error = error.empty() ? "USB export failed" : error;
        return result;
    }
    if (!result.export_result.ok || result.export_result.failed > 0 || result.export_result.copied == 0)
    {
        result.message = "Copia portatil parcial o no confirmada";
        return result;
    }
    report_progress("Comprobando que aparece la copia en el USB");
    const auto refreshed = saves(job.type, "");
    if (refreshed.error.empty())
    {
        result.portable_detected = hkl::portable_matches(refreshed.saves, *selected, job.usb) == 1;
        result.saves = refreshed.saves;
    }
    result.message = result.portable_detected ? "Copia portatil localizada" : "Copia portatil no confirmada";
    return result;
}

Result Worker::icon(const Job &job)
{
    Result result;
    result.type = job.type;
    result.title_id = job.title_id;
    result.save_name = job.save_name;
    result.mounted_icon = job.mounted_icon;
    std::string error;
    if (job.mounted_icon)
    {
        HttpResponse response = get("/api/icon");
        if (successful(response, &error) && decode_png(response.body, &result.image, &error))
            return result;
    }
    if (!fetch_title_icon(job.title_id, &result.image, &error))
        result.error = error;
    return result;
}

Result Worker::prepare_import()
{
    std::vector<User> users;
    HttpResponse response = get("/api/users");
    std::string error;
    if (!successful(response, &error) || !parse_users(response.body, &users, &error))
        return failure(JobType::prepare_import,
                       error.empty() ? "Could not read PS5 accounts" : error);
    Result result = saves(JobType::prepare_import, "");
    result.users = std::move(users);
    return result;
}

Result Worker::import_save(const Job &job)
{
    report_progress("Comprobando el usuario y el destino");
    std::string backup_path;
    bool backup_verified = false;
    const auto abort = [&](const std::string &message)
    {
        auto result = failure(job.type, message);
        result.backup_path = backup_path;
        result.backup_verified = backup_verified;
        result.destination_existed = job.overwrite_confirmed;
        return result;
    };
    Status initial;
    if (!healthy(&initial) || initial.mounted)
        return abort("Cierra el juego y cualquier montaje antes de restaurar.");
    auto fresh = prepare_import();
    const auto valid_user = [&](const Result &r)
    {
        return hkl::uid_valid(job.account_id) &&
            std::count_if(r.users.begin(), r.users.end(), [&](const User &u)
                         { return u.id == job.account_id; }) == 1;
    };
    if (!fresh.error.empty() || !valid_user(fresh))
        return abort("No se pudo verificar el usuario de destino.");
    const auto *selected = hkl::source(fresh.saves, job.source_path, job.title_id, job.save_name,
                                       job.source_type, true);
    if (!selected)
        return abort("La copia seleccionada ya no esta disponible. Actualiza la lista.");
    auto matches = hkl::targets(fresh.saves, *selected, job.account_id);
    if (matches.size() > 1 || (!matches.empty()) != job.overwrite_confirmed)
        return abort("La partida de destino ha cambiado. Vuelve a confirmar.");
    if (!matches.empty() && job.backup_before_restore)
    {
        const auto expected_path = matches.front()->path;
        if (expected_path.empty())
            return abort("No se puede identificar la partida de destino.");
        const auto archive = backup_archive(*matches.front(), -1, [this](const std::string& phase,std::uint64_t bytes) {
            report_progress("Copia previa: " + phase, bytes);
        });
        backup_path = archive.path;
        if (!archive.ok)
            return abort("Restauracion cancelada: " + archive.error);
        backup_verified = true;
        report_progress("Copia previa comprobada. Revisando destino");
        fresh = prepare_import();
        if (!fresh.error.empty() || !valid_user(fresh))
            return abort("Usuario cambiado despues de la copia; no se ha restaurado.");
        selected = hkl::source(fresh.saves, job.source_path, job.title_id, job.save_name,
                               job.source_type, true);
        if (!selected)
            return abort("Origen cambiado despues de la copia; no se ha restaurado.");
        matches = hkl::targets(fresh.saves, *selected, job.account_id);
        if (matches.size() != 1 || matches.front()->path != expected_path)
            return abort("Destino cambiado despues de la copia; no se ha restaurado.");
    }
    Status before_restore;
    if (!healthy(&before_restore) || before_restore.mounted)
        return abort("Estado del servicio cambiado. No se ha enviado la restauracion.");
    const std::string path = import_path(selected->index, job.account_id);
    if (path.empty())
        return abort("Solicitud de restauracion no valida.");
    report_progress("Garlic esta restaurando la partida. No apagues la consola");
    HttpResponse response = get(path, 15 * 60);
    Result result;
    result.type = job.type;
    result.backup_path = backup_path;
    result.backup_verified = backup_verified;
    result.destination_existed = job.overwrite_confirmed;
    result.write_requested = true;
    Status status;
    if (healthy(&status))
    {
        result.mount_released = !status.mounted;
        if (!status.mounted)
            mounted_by_app_ = false;
    }
    // Without a status response, the mount state is unknown, not released.
    result.title_id = job.title_id;
    result.save_name = job.save_name;
    std::string error;
    if (!successful(response, &error) ||
        !parse_import(response.body, &result.import_result, &error))
    {
        result.error = error.empty() ? "La restauracion USB no devolvio un resultado valido" : error;
        return result;
    }
    report_progress("Comprobando la biblioteca tras la restauracion");
    Result refreshed = saves(JobType::import_save, "");
    const auto warn = [&](const std::string& message){
        if(!result.import_result.warning.empty()) result.import_result.warning += "; ";
        result.import_result.warning += message;
    };
    if (!result.mount_released)
        warn("No se pudo confirmar el desmontaje; revisa el estado antes de abrir el juego.");
    if (refreshed.error.empty())
    {
        const auto count = std::count_if(refreshed.saves.begin(), refreshed.saves.end(), [&](const Save& s){
            return !s.usb && s.uid == job.account_id && s.title_id == job.title_id &&
                   s.type == job.source_type && hkl::slot(s.save_name) == hkl::slot(job.save_name);
        });
        if(count != 1) warn("No se pudo confirmar una partida de destino unica en la biblioteca.");
        result.saves = std::move(refreshed.saves);
    }
    else
        warn("No se pudo actualizar la biblioteca: " + refreshed.error);
    result.message = "Orden de restauracion aceptada por Garlic";
    return result;
}

bool Worker::healthy(Status *status)
{
    if (hooks_.healthy)
        return hooks_.healthy(status);
    HttpResponse response = get("/api/status");
    if (!successful(response, &response.error))
        return false;
    std::string error;
    return parse_status(response.body, status, &error);
}

void Worker::unmount_if_needed()
{
    if (!mounted_by_app_)
        return;
    (void)get("/api/unmount");
    mounted_by_app_ = false;
}

} // namespace garlic
