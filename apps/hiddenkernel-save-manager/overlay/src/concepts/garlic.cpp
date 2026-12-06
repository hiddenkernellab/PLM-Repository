// Garlic Save Companion - a console-grade Garlic SaveMgr front end.
// Copyright (C) 2026 SvenGDK
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concepts/concepts.hpp"

#include "core/save_file.hpp"
#include "garlic/worker.hpp"
#include "garlic/hkl_saves.hpp"
#include "garlic/hkl_lan.hpp"
#include "platform/ps5/system.hpp"
#include "ui/components.hpp"
#include "ui/glyphs.hpp"
#include "ui/motion.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

#if !defined(__linux__)
extern "C" int sceUserServiceGetInitialUser(int *user);
#endif

namespace hui::concepts
{
namespace
{

using gfx::Color;
using gfx::Rect;

[[maybe_unused]] std::string initial_console_user()
{
#if !defined(__linux__)
    int user = -1;
    if (sceUserServiceGetInitialUser(&user) == 0 && user >= 0)
    {
        char id[9]{};
        std::snprintf(id, sizeof(id), "%08x", static_cast<unsigned>(user));
        return id;
    }
#endif
    return {};
}

constexpr float kMargin = 96.0f;
constexpr float kRight = 1824.0f;
const Color kInk = Color::rgb(0xf2f4ff);
const Color kMuted = Color::rgb(0xa6b0ca);
const Color kAccent = Color::rgb(0xf0c75e);
const Color kBlue = Color::rgb(0x74c7ee);

[[maybe_unused]] constexpr app::TourStep kTour[] = {
    {0.5f, action_bit(Action::page_next)},
    {0.5f, 0, Direction::none, "other-user"},
    {0.5f, action_bit(Action::page_prev)},
    {0.5f, 0, Direction::none, "test-user"},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "title-saves"},
    {0.5f, 0, Direction::right},
    {0.5f, 0, Direction::none, "selection"},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "details"},
    {0.5f, action_bit(Action::confirm)},
    {0.6f, 0, Direction::none, "files"},
    {0.4f, action_bit(Action::north)},
    {0.6f, 0, Direction::none, "files-refreshed"},
    {0.5f, action_bit(Action::west)},
    {0.6f, 0, Direction::none, "unmounted"},
    {0.5f, action_bit(Action::confirm)},
    {0.6f, 0, Direction::none, "artwork"},
    {0.3f, 0, Direction::down},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "usb-options"},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "usb-drives"},
    {0.5f, action_bit(Action::confirm)},
    {0.2f, 0, Direction::none, "usb-exporting"},
    {1.2f, 0, Direction::none, "usb-decrypted"},
    {0.5f, action_bit(Action::back)},
    {0.3f, 0, Direction::down},
    {0.5f, action_bit(Action::confirm)},
    {0.3f, 0, Direction::down},
    {0.5f, action_bit(Action::confirm)},
    {0.4f, action_bit(Action::confirm)},
    {1.2f, 0, Direction::none, "usb-encrypted"},
    {0.5f, action_bit(Action::back)},
    {0.5f, action_bit(Action::back)},
    {0.5f, action_bit(Action::back), Direction::none, "return-library"},
    {0.5f, action_bit(Action::west)},
    {0.5f, 0, Direction::none, "usb-titles"},
    {0.5f, 0, Direction::right},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "usb-saves"},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "usb-source"},
    {0.3f, 0, Direction::down},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "import-account"},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "import-confirm"},
    {0.2f, 0, Direction::right},
    {0.5f, action_bit(Action::confirm)},
    {0.2f, 0, Direction::none, "importing"},
    {1.2f, 0, Direction::none, "import-complete"},
    {0.5f, action_bit(Action::confirm)},
    {0.3f, 0, Direction::down},
    {0.5f, action_bit(Action::confirm)},
    {0.4f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "import-overwrite"},
    {0.5f, action_bit(Action::back)},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::down},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "import-other-account-overwrite"},
    {0.5f, action_bit(Action::back)},
    {0.5f, action_bit(Action::back)},
    {0.5f, 0, Direction::none, "import-cancelled"},
};

[[maybe_unused]] constexpr app::TourStep kConsoleTour[] = {
    {0.5f, 0, Direction::none, "titles"},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "title-saves"},
    {0.5f, 0, Direction::right},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "details"},
    {0.5f, 0, Direction::down},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "usb-options"},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "usb-drives"},
    {0.5f, action_bit(Action::back)},
    {0.5f, action_bit(Action::back)},
    {0.5f, action_bit(Action::back)},
    {0.5f, action_bit(Action::west)},
    {0.5f, 0, Direction::none, "usb-titles"},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "usb-saves"},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "usb-details"},
    {0.5f, 0, Direction::down},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "import-account"},
    {0.5f, action_bit(Action::confirm)},
    {0.5f, 0, Direction::none, "import-confirm"},
    {0.5f, action_bit(Action::back)},
    {0.5f, action_bit(Action::back)},
    {0.5f, 0, Direction::none, "import-cancelled"},
};

enum class Page : std::uint8_t
{
    loading,
    library,
    saves,
    details,
    files,
    exporting,
    importing,
    error,
};

struct TitleEntry
{
    std::string id;
    std::string name;
    std::string type;
    int console_saves = 0;
    int usb_saves = 0;
    int console_backups = 0;
};

const char *kTechniques[] = {
    "Title-grouped console and USB libraries with landscape game artwork",
    "Per-title metadata loaded off thread; mounted icons override individual saves",
    "Decrypted and encrypted USB exports, with account-selected import and safe confirmation",
    "A sortable file table backed by Garlic's live mount API and bounded background workers",
};

std::string display_title(const garlic::Save &save)
{
    return save.title_name.empty() ? save.title_id : save.title_name;
}

std::string format_size(std::int64_t bytes)
{
    char text[64];
    if (bytes < 1024)
        std::snprintf(text, sizeof(text), "%lld B", static_cast<long long>(bytes));
    else if (bytes < 1024 * 1024)
        std::snprintf(text, sizeof(text), "%.1f KiB", bytes / 1024.0);
    else if (bytes < 1024 * 1024 * 1024)
        std::snprintf(text, sizeof(text), "%.1f MiB", bytes / (1024.0 * 1024.0));
    else
        std::snprintf(text, sizeof(text), "%.1f GiB", bytes / (1024.0 * 1024.0 * 1024.0));
    return text;
}

std::string uppercase(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

std::string spaced_path(std::string_view path)
{
    std::string result;
    result.reserve(path.size() + 12);
    for (const char c : path)
    {
        result.push_back(c);
        if (c == '/')
            result.push_back(' ');
    }
    return result;
}

ui::DetailItem detail(std::string label, std::string value, bool header = false)
{
    return {std::move(label), std::move(value), header, false, false, {}, 0};
}

ui::ListItem export_row(std::string title, std::string subtitle, int tag, bool header = false,
                        bool disabled = false)
{
    return {std::move(title), std::move(subtitle), {}, {}, {}, false, disabled, header, tag};
}

void garlic_mark(gfx::DrawList &list, float cx, float cy, float size, Color color,
                 std::uint32_t texture = 0)
{
    if (texture != 0)
    {
        list.image(texture, {cx - size * 0.5f, cy - size * 0.5f, size, size}, gfx::kFullUv,
                   Color::rgb(0xffffff), size * 0.12f);
        return;
    }
    list.line(cx, cy - size * 0.08f, cx + size * 0.15f, cy - size * 0.46f, size * 0.085f, color);
    list.line(cx + size * 0.07f, cy - size * 0.29f, cx - size * 0.14f, cy - size * 0.43f,
              size * 0.065f, color);
    list.rounded_rect({cx - size * 0.36f, cy - size * 0.13f, size * 0.31f, size * 0.53f},
                      size * 0.16f, color.with_alpha(0.68f));
    list.rounded_rect({cx + size * 0.05f, cy - size * 0.13f, size * 0.31f, size * 0.53f},
                      size * 0.16f, color.with_alpha(0.68f));
    list.rounded_rect({cx - size * 0.22f, cy - size * 0.18f, size * 0.44f, size * 0.63f},
                      size * 0.22f, color);
    list.line(cx - size * 0.2f, cy + size * 0.43f, cx - size * 0.25f, cy + size * 0.51f,
              size * 0.035f, color);
    list.line(cx, cy + size * 0.43f, cx, cy + size * 0.53f, size * 0.035f, color);
    list.line(cx + size * 0.2f, cy + size * 0.43f, cx + size * 0.25f, cy + size * 0.51f,
              size * 0.035f, color);
}

class Garlic final : public app::Concept
{
  public:
    explicit Garlic(app::Context &context) : context_(context)
    {
        theme_ = ui::themes().front();
        theme_.id = "garlic";
        theme_.name = "Garlic";
        theme_.family = "Herramientas nativas de partidas";
        theme_.summary = "Biblioteca de partidas con detalles y copias de seguridad";
        theme_.page = Color::rgb(0x0d1020);
        theme_.surface = Color::rgb(0x1a2138);
        theme_.surface_high = Color::rgb(0x293451);
        theme_.text = kInk;
        theme_.text_muted = kMuted;
        theme_.primary = kAccent;
        theme_.on_primary = Color::rgb(0x171307);
        theme_.accent = kBlue;
        theme_.focus = kAccent;

        loader_.style.theme = theme_;
        loader_.style.indicator = ui::LoadingIndicator::spinner;
        loader_.title = "HiddenKernel Save Manager";
        loader_.subtitle = "Conectando al servicio local de partidas";
        loader_.set_stages({{"Comprobando Garlic", 1}, {"Leyendo partidas", 1}});
        loader_.set_tips({"X abre un juego y despues una partida. Circulo vuelve atras.",
                          "L1 y R1 cambian de usuario. Cuadrado alterna consola y USB.",
                          "Al salir solo se desmontan partidas abiertas por esta aplicacion."});

        grid_.style.theme = theme_;
        grid_.style.columns = 3;
        grid_.style.card.art_aspect = 16.0f / 9.0f;
        grid_.style.card.glow = true;
        grid_.style.card.badge_corner = ui::CardCorner::top_right;
        grid_.set_bounds({kMargin, 250, 1008, 670});
        grid_.art = [this](ui::Canvas &canvas, const Rect &art, float radius,
                           const ui::CardItem &item, float focus)
        {
            canvas.list.gradient_rect(art, radius, item.top, item.bottom);
            canvas.list.circle(art.cx(), art.cy() - 12, 75 + focus * 5,
                               Color::rgb(0xffffff, 0.045f));
            if (item.texture != 0)
            {
                canvas.list.image(item.texture, art,
                                  ui::cover_uv(gfx::kFullUv, item.image_aspect, art),
                                  Color::rgb(0xffffff), radius);
            }
            else
            {
                garlic_mark(canvas.list, art.cx(), art.cy() - 8, 104, kAccent.with_alpha(0.78f),
                            logo_texture_);
            }
            ui::text(canvas.list, canvas.fonts.semibold,
                     page_ == Page::library ? "JUEGO" : "PARTIDA", art.x + 22, art.y + art.h - 22,
                     16, kInk.with_alpha(0.64f), gfx::Align::left, 2.0f);
        };

        preview_.style.theme = theme_;
        preview_.style.panel = false;
        preview_.style.row_height = 50;
        preview_.style.label_size = 20;
        preview_.style.value_size = 24;
        preview_.set_bounds({1184, 458, 616, 284});
        preview_.set_active(false);

        details_.style.theme = theme_;
        details_.style.row_height = 43;
        details_.style.label_size = 20;
        details_.style.value_size = 23;
        details_.set_bounds({1160, 250, 664, 370});
        details_.set_active(false);

        actions_.style.theme = theme_;
        actions_.style.layout = ui::GroupLayout::column;
        actions_.style.height = 72;
        actions_.style.text_size = 24;
        actions_.style.gap = 16;
        actions_.set_bounds({1160, 728, 664, 168});

        files_.style.theme = theme_;
        files_.set_columns({
            {"Nombre", 0, 4.0f, gfx::Align::left, true, true, true, {}},
            {"Tipo", 180, 1.0f, gfx::Align::left, false, false, true, {}},
            {"Tamano", 220, 1.0f, gfx::Align::right, true, false, true, {}},
        });
        files_.set_bounds({kMargin, 370, 1728, 548});

        empty_.style.theme = theme_;
        empty_.style.panel = true;
        empty_.style.float_icon = false;
        empty_.set_bounds({616, 360, 688, 400});
        empty_.title = "No se encontraron partidas";
        empty_.body = "Crea una partida desde el juego y actualiza la biblioteca.";
        empty_.action = "Actualizar biblioteca";

        error_.style.theme = theme_;
        error_.style.panel = true;
        error_.style.float_icon = false;
        error_.set_bounds({616, 340, 688, 430});
        error_.action = "Intentar de nuevo";

        crumbs_.style.theme = theme_;
        crumbs_.set_bounds({kMargin, 172, 1200, 44});

        toasts_.style.theme = theme_;
        toasts_.style.anchor = ui::ToastAnchor::top_right;
        toasts_.style.margin = kMargin;
        toasts_.style.width = 560;
        toasts_.style.body_lines = 3;
        toasts_.set_bounds({0, 100, gfx::kVirtualWidth, 860});

        export_sheet_.style.theme = theme_;
        export_sheet_.style.size = 720;
        export_sheet_.style.footer = 96;
        export_sheet_.set_title("Guardar copia");
        export_options_.style.theme = theme_;
        export_options_.style.row_height = 76;
        export_options_.style.title_size = 26;
        export_options_.style.subtitle_size = 20;
        export_options_.set_bounds(export_sheet_.content_rect());
        export_options_.set_active(false);
        export_sheet_.content = [this](ui::Canvas &canvas, const Rect &area, float)
        {
            export_options_.draw(canvas);
            ui::text(canvas.list, canvas.fonts.regular,
                     "Copia portatil temporalmente desactivada por seguridad.", area.x, area.y + area.h - 20,
                     21, kMuted);
        };

        account_sheet_.style.theme = theme_;
        account_sheet_.style.size = 640;
        account_sheet_.style.footer = 96;
        account_sheet_.set_title("Seleccionar usuario");
        account_users_.style.theme = theme_;
        account_users_.style.row_height = 76;
        account_users_.style.title_size = 26;
        account_users_.style.subtitle_size = 20;
        account_users_.set_bounds(account_sheet_.content_rect());
        account_users_.set_active(false);
        account_sheet_.content = [this](ui::Canvas &canvas, const Rect &area, float)
        {
            account_users_.draw(canvas);
            ui::text(canvas.list, canvas.fonts.regular,
                     "Garlic sets save ownership for this account.", area.x, area.y + area.h - 20,
                     21, kMuted);
        };
        import_dialog_.style.theme = theme_;
        import_dialog_.style.width = 820;
        import_dialog_.style.centered = false;
        import_dialog_.style.body_lines = 8;
        import_dialog_.style.buttons = ui::DialogButtons::stacked;
        result_dialog_.style.theme = theme_;
        result_dialog_.style.width = 1000;
        result_dialog_.style.centered = false;
        result_dialog_.style.body_lines = 12;

        palette_[0].snap(Color::rgb(0x0b1026));
        palette_[1].snap(Color::rgb(0x241548));
        palette_[2].snap(Color::rgb(0x1a4d73));
        palette_[3].snap(Color::rgb(0x744a96));
        loader_.art = [this](ui::Canvas &canvas, const Rect &screen, float)
        { garlic_mark(canvas.list, screen.cx(), screen.cy() - 48, 256, kAccent, logo_texture_); };
        load_logo();
    }

    ~Garlic() override
    {
        clear_artwork();
        if (logo_texture_ != 0 && context_.texture_destructor)
            context_.texture_destructor(logo_texture_);
    }

    const app::ConceptInfo &info() const override
    {
        static const app::ConceptInfo kInfo{
            "garlic",
            "HiddenKernel Saves",
            "Your PS5 save library, with a controller in mind",
            "src/concepts/garlic.cpp",
            audio::SoundSet::glass,
            kAccent,
            kTechniques,
        };
        return kInfo;
    }

    void enter() override
    {
        lan_.stop();
        page_age_ = 0.0f;
        mounted_by_app_ = false;
        daemon_mounted_ = false;
        quitting_ = false;
        source_usb_ = false;
        selected_ = 0;
        selected_title_index_ = 0;
        selected_title_.clear();
        titles_.clear();
        all_saves_.clear();
        saves_.clear();
        results_.clear();
        pending_artwork_.clear();
        pending_batch_.clear();
        artwork_inflight_.clear();
        show_backups_ = false;
        hidden_backups_ = 0;
        fixture_delay_ = 0.0f;
        refresh_after_result_ = false;
        export_drives_ = false;
        export_sheet_.dismiss();
        account_sheet_.dismiss();
        import_dialog_.dismiss();
        result_dialog_.dismiss();
        loader_.title = "HiddenKernel Save Manager";
        loader_.subtitle = "Conectando al servicio local de partidas";
        loader_.set_stages({{"Comprobando Garlic", 1}, {"Leyendo partidas", 1}});
        set_page(Page::loading);
        loader_.show(feedback_placeholder_);
        start({garlic::JobType::startup, -1, {}});
#if defined(__linux__)
        garlic::Result startup;
        startup.type = garlic::JobType::startup;
        startup.saves = fixtures();
        startup.users = {{"10000000", "Test User"}, { "20000000", "Other User" }};
        startup.account_id = "10000000";
        startup.started_daemon = true;
        results_.push_back(std::move(startup));
#endif
    }

    void update(const InputFrame &input, float dt, app::Feedback &feedback) override
    {
        clock_ += dt;
        page_age_ += dt;
        poll_results(dt, feedback);
        if (!quitting_) lan_.tick(dt);
        if (!quitting_ && (page_ == Page::library || page_ == Page::saves))
            request_next_artwork();
        loader_.update(dt);
        grid_.update(dt);
        preview_.update(dt);
        details_.update(dt);
        actions_.update(dt);
        files_.update(dt);
        empty_.update(dt);
        error_.update(dt);
        crumbs_.update(dt);
        toasts_.update(dt, feedback);
        export_sheet_.update(dt);
        export_options_.update(dt);
        account_sheet_.update(dt);
        account_users_.update(dt);
        import_dialog_.update(dt);
        result_dialog_.update(dt);
#if !defined(__linux__)
        if(page_ == Page::exporting || page_ == Page::importing)
        {
            const auto progress = worker_.progress();
            if(!progress.phase.empty())
            {
                loader_.subtitle = progress.phase;
                if(progress.bytes)
                    loader_.subtitle += " - " + std::to_string(progress.bytes / (1024*1024)) + " MiB";
            }
        }
#endif
        for (ui::SpringColor &color : palette_)
            color.update(dt, context_.settings.reduced_motion ? 40.0f : 4.0f);
        sync_actions();

        if (quitting_)
        {
#if !defined(__linux__)
            if (!worker_.busy())
            {
                worker_.stop();
                hui::sys::quit();
            }
#endif
            return;
        }
        if (result_dialog_.is_open())
        {
            (void)result_dialog_.handle(input, feedback);
            if (!result_dialog_.is_open() && refresh_after_result_)
            {
                refresh_after_result_ = false;
                start({garlic::JobType::refresh_saves});
            }
            return;
        }
        if (input.is_pressed(Action::menu))
        {
            begin_quit(feedback);
            return;
        }
        if (input.is_pressed(Action::page_prev) || input.is_pressed(Action::page_next))
        {
            const int direction = input.is_pressed(Action::page_next) ? 1 : -1;
            if (account_sheet_.is_open())
                cycle_account(direction, feedback);
            else if ((page_ == Page::library || page_ == Page::saves) && !export_sheet_.is_open() &&
                     !import_dialog_.is_open())
                cycle_user(direction, feedback);
            return;
        }
        if (import_dialog_.is_open())
        {
            if (import_dialog_.handle(input, feedback) == ui::Event::activated &&
                import_dialog_.choice() >= 1)
                confirm_import(import_dialog_.choice() != 2);
            return;
        }
        if (account_sheet_.is_open())
        {
            if (account_sheet_.handle(input, feedback) == ui::Event::none &&
                account_users_.handle(input, feedback) == ui::Event::activated)
                choose_import_account(account_users_.focus(), feedback);
            return;
        }
        if (export_sheet_.is_open())
        {
            if (export_sheet_.handle(input, feedback) == ui::Event::none &&
                export_options_.handle(input, feedback) == ui::Event::activated)
                choose_export(export_options_.focus());
            return;
        }
        if (page_ == Page::loading || page_ == Page::exporting || page_ == Page::importing)
        {
            (void)loader_.handle(input, feedback);
            return;
        }
        if (page_ == Page::error)
        {
            if (input.is_pressed(Action::confirm))
                enter();
            else if (input.is_pressed(Action::back))
                begin_quit(feedback);
            return;
        }
        if (input.is_pressed(Action::back))
        {
            feedback.play(audio::Cue::back);
            if (page_ == Page::library)
                begin_quit(feedback);
            else if (page_ == Page::saves)
                set_page(Page::library);
            else if (page_ == Page::files)
                set_page(Page::details);
            else
                set_page(Page::saves);
            return;
        }
        if (input.is_pressed(Action::touch) && (page_ == Page::library || page_ == Page::saves))
        {
            std::string body=lan_.active()?"Deteccion LAN activa. Dispositivos no autenticados.":"Deteccion LAN no disponible.";
            for(const auto& peer:lan_.peers())body+="\nPS5 en "+peer.ip;
            if(lan_.active()&&lan_.peers().empty())body+="\nAbre HiddenKernel Saves en la otra PS5.";
            body+="\nEl envio de partidas aun no esta habilitado.";
            show_result(ui::StatusKind::info,"Consolas en red local",body,feedback);
            return;
        }
        if (input.is_pressed(Action::jump_prev) && (page_ == Page::library || page_ == Page::saves) && !source_usb_ && !busy() && !daemon_mounted_)
        {
            show_export_options(feedback,true);
            return;
        }
        if (input.is_pressed(Action::jump_next) && page_ == Page::saves && !source_usb_ && !busy() && !daemon_mounted_)
        {
            show_backups_ = !show_backups_;
            update_saves(all_saves_);
            feedback.play(audio::Cue::focus);
            return;
        }
        if (input.is_pressed(Action::north))
        {
            if (page_ == Page::library || page_ == Page::saves)
                start({garlic::JobType::refresh_saves, -1, {}});
            else if (page_ == Page::files)
                start({garlic::JobType::refresh_files, -1, {}});
        }
        if (input.is_pressed(Action::west))
        {
            if (page_ == Page::files)
                start({garlic::JobType::unmount, -1, {}});
            else if (page_ == Page::library || page_ == Page::saves)
                cycle_source(feedback);
            return;
        }

        switch (page_)
        {
        case Page::library:
            if (grid_.handle(input, feedback) == ui::Event::activated)
                open_title(feedback);
            else if (grid_.count() == 0 && input.is_pressed(Action::confirm))
                start({garlic::JobType::refresh_saves, -1, {}});
            if (page_ == Page::library && grid_.focus() != selected_title_index_)
            {
                selected_title_index_ = grid_.focus();
                if (const TitleEntry *title = selected_title())
                    selected_title_ = title->id;
                update_preview();
                update_palette();
            }
            break;
        case Page::saves:
            if (grid_.handle(input, feedback) == ui::Event::activated)
                open_details(feedback);
            else if (saves_.empty() && input.is_pressed(Action::confirm))
                start({garlic::JobType::refresh_saves, -1, {}});
            if (grid_.focus() != selected_)
            {
                selected_ = grid_.focus();
                update_preview();
                update_palette();
            }
            break;
        case Page::details:
            if (actions_.handle(input, feedback) == ui::Event::activated)
                run_action(actions_.focus(), feedback);
            break;
        case Page::files:
            files_.handle(input, feedback);
            break;
        case Page::loading:
        case Page::exporting:
        case Page::importing:
        case Page::error:
            break;
        }
    }

    void draw(app::Frame &frame) const override
    {
        frame.backdrop.mode = gfx::BackdropMode::gradient;
        for (int i = 0; i < 4; ++i)
            frame.backdrop.colors[i] = palette_[i].value();
        frame.backdrop.time = context_.settings.reduced_motion ? 0.0f : clock_;
        gfx::DrawList &list = frame.scene;
        ui::Canvas scene{list, context_.fonts, frame.glass_texture, clock_};

        if (page_ == Page::loading || page_ == Page::exporting || page_ == Page::importing ||
            quitting_)
        {
            loader_.draw(scene);
            toasts_.draw(scene);
            return;
        }
        draw_header(list);
        crumbs_.draw(scene);

        switch (page_)
        {
        case Page::library:
        case Page::saves:
            if (grid_.count() == 0)
                empty_.draw(scene);
            else
            {
                grid_.draw(scene);
                draw_selection_panel(scene);
            }
            if (page_ == Page::saves && !source_usb_)
                draw_hints(list, {{ui::Button::cross, "Gestionar"}, {ui::Button::triangle, "Actualizar"},
                                  {ui::Button::square, "USB"}, {ui::Button::l1, "Usuario", ui::Button::r1},
                                  {ui::Button::l2, "Copiar todo"},
                                  {ui::Button::r2, show_backups_ ? "Ocultar respaldos" : "Ver respaldos"},
                                  {ui::Button::options, "Salir"}});
            else
                draw_hints(list, {{ui::Button::cross, page_ == Page::library ? "Ver juego" : "Gestionar"},
                                  {ui::Button::triangle, "Actualizar"},
                                  {ui::Button::square, source_usb_ ? "Consola" : "USB"},
                                  {ui::Button::l1, "Usuario", ui::Button::r1},
                                  {ui::Button::l2, source_usb_ ? "" : "Copiar todo"},
                                  {ui::Button::options, "Salir"}});
            break;
        case Page::details:
            draw_save_hero(scene);
            details_.draw(scene);
            actions_.draw(scene);
            if (!export_sheet_.visible() && !account_sheet_.visible() && !import_dialog_.visible())
                draw_hints(list, {{ui::Button::cross, "Elegir"},
                                  {ui::Button::circle, "Volver"},
                                  {ui::Button::options, "Cerrar"}});
            break;
        case Page::files:
            draw_mount_summary(scene);
            if (file_count_ == 0)
                empty_.draw(scene);
            else
                files_.draw(scene);
            draw_hints(list, {{ui::Button::triangle, "Actualizar"},
                              {ui::Button::square, "Desmontar"},
                              {ui::Button::circle, "Volver"}});
            break;
        case Page::error:
            error_.draw(scene);
            draw_hints(list, {{ui::Button::cross, "Reintentar"}, {ui::Button::circle, "Cerrar"}});
            break;
        case Page::loading:
        case Page::exporting:
        case Page::importing:
            break;
        }
        toasts_.draw(scene);
        if (export_sheet_.visible() || account_sheet_.visible() || import_dialog_.visible() || result_dialog_.visible())
        {
            frame.glass = true;
            ui::Canvas overlay{frame.overlay, context_.fonts, frame.glass_texture, clock_};
            export_sheet_.draw(overlay);
            account_sheet_.draw(overlay);
            import_dialog_.draw(overlay);
            result_dialog_.draw(overlay);
            if (result_dialog_.visible())
                draw_hints(frame.overlay, {{ui::Button::cross, "Aceptar"}, {ui::Button::circle, "Volver"}});
            else if (import_dialog_.visible())
                draw_hints(frame.overlay,
                           {{ui::Button::cross, "Elegir"}, {ui::Button::circle, "Cancelar"}});
            else if (account_sheet_.visible())
                draw_hints(frame.overlay, {{ui::Button::cross, "Elegir usuario"},
                                           {ui::Button::l1, "Usuario anterior"},
                                           {ui::Button::r1, "Usuario siguiente"},
                                           {ui::Button::circle, "Volver"}});
            else
                draw_hints(frame.overlay,
                           {{ui::Button::cross, export_drives_ ? "Elegir unidad" : "Elegir copia"},
                            {ui::Button::circle, "Volver"}});
        }
    }

    std::span<const app::TourStep> tour() const override
    {
#if defined(__linux__)
        return kTour;
#else
        return kConsoleTour;
#endif
    }

    void shutdown() override
    {
        lan_.stop();
        pending_artwork_.clear();
        worker_.stop();
    }

  private:
    const garlic::Save *selected_save() const
    {
        return selected_ >= 0 && static_cast<std::size_t>(selected_) < saves_.size()
                   ? &saves_[static_cast<std::size_t>(selected_)]
                   : nullptr;
    }

    const TitleEntry *selected_title() const
    {
        return selected_title_index_ >= 0 &&
                       static_cast<std::size_t>(selected_title_index_) < titles_.size()
                   ? &titles_[static_cast<std::size_t>(selected_title_index_)]
                   : nullptr;
    }

    const TitleEntry *current_title() const
    {
        const auto found = std::find_if(titles_.begin(), titles_.end(), [&](const TitleEntry &title)
                                        { return title.id == selected_title_; });
        return found == titles_.end() ? nullptr : &*found;
    }

    std::string current_title_name() const
    {
        if (const TitleEntry *title = current_title())
            return title->name;
        if (const garlic::Save *save = selected_save())
            return display_title(*save);
        return selected_title_;
    }

    void load_logo()
    {
#if defined(__linux__)
        const std::string path = std::string(HUI_SOURCE_DIR) + "/assets/branding/garlic-logo.png";
#else
        const std::string path = "/app0/assets/branding/garlic-logo.png";
#endif
        std::string bytes;
        std::string error;
        garlic::Image image;
        if (!hui::save::read_file(path, &bytes) || !garlic::decode_png(bytes, &image, &error))
        {
            hui::sys::log("[Garlic] branding unavailable: %s", error.c_str());
            return;
        }
        if (context_.texture_factory)
            logo_texture_ = context_.texture_factory(image.width, image.height, image.rgba.data());
    }

    static std::string artwork_key(std::string_view title_id, std::string_view save_name = {})
    {
        return save_name.empty() ? std::string(title_id)
                                 : std::string(title_id) + "/" + std::string(save_name);
    }

    std::uint32_t artwork_for(const garlic::Save &save) const
    {
        auto found = artwork_.find(artwork_key(save.title_id, save.save_name));
        return found == artwork_.end() ? artwork_for_title(save.title_id) : found->second;
    }

    std::uint32_t artwork_for_title(std::string_view title_id) const
    {
        auto found = artwork_.find(artwork_key(title_id));
        if (found == artwork_.end())
        {
            const auto fallback = title_artwork_fallback_.find(std::string(title_id));
            if (fallback != title_artwork_fallback_.end())
                found = artwork_.find(fallback->second);
        }
        return found == artwork_.end() ? 0 : found->second;
    }

    float artwork_aspect_for(const garlic::Save &save) const
    {
        auto found = artwork_aspects_.find(artwork_key(save.title_id, save.save_name));
        return found == artwork_aspects_.end() ? artwork_aspect_for_title(save.title_id) : found->second;
    }

    float artwork_aspect_for_title(std::string_view title_id) const
    {
        auto found = artwork_aspects_.find(artwork_key(title_id));
        if (found == artwork_aspects_.end())
        {
            const auto fallback = title_artwork_fallback_.find(std::string(title_id));
            if (fallback != title_artwork_fallback_.end())
                found = artwork_aspects_.find(fallback->second);
        }
        return found == artwork_aspects_.end() ? 16.0f / 9.0f : found->second;
    }

    void clear_artwork()
    {
        if (context_.texture_destructor)
            for (const auto &[key, texture] : artwork_)
                if (texture != 0)
                    context_.texture_destructor(texture);
        artwork_.clear();
        artwork_aspects_.clear();
        title_artwork_fallback_.clear();
    }

    void queue_artwork()
    {
        for (const garlic::Save &save : all_saves_)
        {
            if (artwork_.contains(artwork_key(save.title_id)) || artwork_inflight_ == save.title_id)
                continue;
            const bool pending = std::any_of(pending_artwork_.begin(), pending_artwork_.end(),
                                             [&](const garlic::Save &candidate)
                                             { return candidate.title_id == save.title_id; });
            if (!pending)
            {
                garlic::Save metadata;
                metadata.title_id = save.title_id;
                metadata.title_name = save.title_name;
                metadata.type = save.type;
                const auto representative=std::find_if(all_saves_.begin(),all_saves_.end(),[&](const garlic::Save& candidate){
                    return candidate.title_id==save.title_id&&!candidate.usb&&!garlic::hkl::system_backup(candidate)&&candidate.uid==selected_uid_&&garlic::hkl::uid_valid(candidate.uid);
                });
                if(representative!=all_saves_.end()){
                    metadata.uid=representative->uid;
                    metadata.save_name=representative->save_name;
                }
                pending_artwork_.push_back(std::move(metadata));
            }
        }
        request_next_artwork();
    }

    void request_next_artwork()
    {
        if (pending_artwork_.empty() || busy() || !artwork_inflight_.empty())
            return;
        const garlic::Save save = pending_artwork_.front();
        pending_artwork_.pop_front();
        artwork_inflight_ = save.title_id;
#if defined(__linux__)
        start({garlic::JobType::load_icon, -1, save.title_id});
#else
        if (!worker_.start({garlic::JobType::load_icon, -1, save.title_id,-1,garlic::UsbExportKind::decrypted_save,save.save_name,save.uid}))
            artwork_inflight_.clear();
#endif
    }

    void apply_artwork(const garlic::Result &result)
    {
        if (result.image.rgba.empty())
        {
            request_next_artwork();
            return;
        }
        const std::string key =
            artwork_key(result.title_id, result.mounted_icon ? result.save_name : "");
        const float aspect =
            static_cast<float>(result.image.width) / static_cast<float>(result.image.height);
        const std::uint32_t texture =
            context_.texture_factory
                ? context_.texture_factory(result.image.width, result.image.height,
                                           result.image.rgba.data())
                : 0;
        if (texture == 0)
            return;
        const auto previous = artwork_.find(key);
        if (previous != artwork_.end() && previous->second != texture && previous->second != 0 &&
            context_.texture_destructor)
            context_.texture_destructor(previous->second);
        artwork_[key] = texture;
        artwork_aspects_[key] = aspect;
        // A save icon is a fallback only; a real title image takes precedence.
        // Store a key, not another owning texture handle.
        if (result.mounted_icon && !artwork_.contains(artwork_key(result.title_id)))
            title_artwork_fallback_.try_emplace(result.title_id, key);
        if (page_ == Page::library)
        {
            for (int i = 0; i < static_cast<int>(titles_.size()); ++i)
            {
                if (titles_[static_cast<std::size_t>(i)].id == result.title_id)
                {
                    grid_.item(i).texture = artwork_for_title(result.title_id);
                    grid_.item(i).image_aspect = artwork_aspect_for_title(result.title_id);
                }
            }
        }
        else if (page_ == Page::saves)
        {
            for (int i = 0; i < static_cast<int>(saves_.size()); ++i)
            {
                const garlic::Save &save = saves_[static_cast<std::size_t>(i)];
                if (save.title_id == result.title_id)
                {
                    grid_.item(i).texture = artwork_for(save);
                    grid_.item(i).image_aspect = artwork_aspect_for(save);
                }
            }
        }
        update_preview();
        request_next_artwork();
    }

    bool busy() const
    {
#if defined(__linux__)
        return fixture_delay_ > 0.0f || !results_.empty();
#else
        return worker_.busy();
#endif
    }

    void sync_actions()
    {
        if (actions_.count() != 2)
            return;
        const garlic::Save *save = selected_save();
        actions_.item(0).disabled = busy();
        actions_.item(1).label =
            save != nullptr && save->usb ? "Restaurar partida" : "Guardar copia";
        actions_.item(1).disabled = busy() || save == nullptr;
    }

    void show_export_options(app::Feedback &feedback, bool whole_title=false)
    {
        const auto *save = selected_save();
        pending_batch_.clear();
        if (whole_title && !source_usb_ && !busy() && !daemon_mounted_)
            pending_batch_=garlic::hkl::title_batch(all_saves_,selected_title_,selected_uid_);
        if(whole_title && pending_batch_.empty())
        {
            toasts_.push(ui::StatusKind::warning,"No se puede copiar el juego","Selecciona un usuario y actualiza la lista.",5.0f);
            return;
        }
        if(whole_title)save=&pending_batch_.front();
        if (!save || save->usb || selected_uid_.empty() || save->uid != selected_uid_)
        {
            toasts_.push(ui::StatusKind::warning, "Selecciona tu usuario",
                         "Usa L1/R1 para elegir el propietario de la partida.", 5.0f);
            return;
        }
        export_drives_ = false;
        pending_archive_ = false;
        export_sheet_.set_title(whole_title ? "Copia completa del juego" : "Guardar copia");
        export_options_.set_items({
            export_row(whole_title ? "Todos los datos ("+std::to_string(pending_batch_.size())+")" : "Guardar partida", whole_title ? "Incluye respaldos del sistema" : "", -1, true),
            export_row("Copiar a otra PS5 (USB)", "Desactivado temporalmente para proteger la partida original", -1, false, true),
            export_row("Copia de seguridad interna", "ZIP cifrado; restauracion directa pendiente", 3),
            export_row("Copia de seguridad en USB", "ZIP cifrado; restauracion directa pendiente", 4),
        });
        export_options_.set_focus(2);
        export_options_.set_active(true);
        export_options_.enter();
        Rect content = export_sheet_.content_rect();
        content.h -= 64;
        export_options_.set_bounds(content);
        export_sheet_.open(feedback);
    }

    void show_usb_drives(const std::vector<int> &drives)
    {
        std::vector<ui::ListItem> items;
        for (int drive : drives)
        {
            items.push_back(export_row("USB " + std::to_string(drive),
                                       "/mnt/usb" + std::to_string(drive) + "/HiddenKernel-Saves",
                                       drive));
        }
        if (drives.empty())
            items.push_back(export_row("No se detecta ningun USB", "Conecta una unidad y vuelve a comprobar",
                                       -1, false, true));
        items.push_back(export_row("Comprobar de nuevo", "Actualizar la lista de USB", -2));
        export_options_.set_items(std::move(items));
        export_options_.set_focus(0);
        export_options_.enter();
    }

    void show_usb_error(const std::string &message)
    {
        export_options_.set_items({
            export_row("No se pudieron comprobar los USB", message, -1, false, true),
            export_row("Intentar de nuevo", "Actualizar la lista de USB", -2),
        });
        export_options_.set_focus(0);
        toasts_.push(ui::StatusKind::warning, "Error al detectar USB", message, 6.0f);
    }

    void start_export(const garlic::Save &save, int usb, bool archive)
    {
        garlic::Job job{garlic::JobType::usb_export, save.index, save.title_id, usb,
                        garlic::UsbExportKind::decrypted_save, save.save_name, save.uid};
        job.source_path = save.path;
        job.source_type = save.type;
        job.archive_backup = archive;
        job.batch = pending_batch_;
        pending_batch_.clear();
        start(job);
    }

    void choose_export(int index)
    {
        const auto *save = pending_batch_.empty()?selected_save():&pending_batch_.front();
        if (!save || save->usb || save->uid != selected_uid_ || index < 0 ||
            static_cast<std::size_t>(index) >= export_options_.items().size())
            return;
        const int tag = export_options_.items()[static_cast<std::size_t>(index)].tag;
        if (!export_drives_)
        {
            if (tag == 3)
            {
                start_export(*save, -1, true);
                return;
            }
            if (tag != 4)
                return;
            pending_archive_ = true;
            export_drives_ = true;
            export_options_.set_items({export_row("Buscando USB", "Comprobando unidades", -1, true)});
            start({garlic::JobType::refresh_usb});
            return;
        }
        if (tag == -2)
            start({garlic::JobType::refresh_usb});
        else if (tag >= 0 && tag <= 7)
            start_export(*save, tag, pending_archive_);
    }

    static std::string normalized_save_name(std::string name)
    {
        return name.starts_with("sdimg_") ? name.substr(6) : name;
    }

    void show_import_accounts(const garlic::Result &result, app::Feedback &feedback)
    {
        users_ = result.users;
        if (users_.empty())
        {
            toasts_.push(ui::StatusKind::danger, "No se encontro ningun usuario de PS5",
                         "Garlic no pudo identificar un usuario para esta restauracion.", 6.0f);
            return;
        }
#if !defined(__linux__)
        // Prefer the detected or explicitly selected console user, never the USB's owner.
        const auto preferred = garlic::hkl::selected_user(users_, selected_uid_);
        if (!preferred.empty())
            for (int i = 0; i < static_cast<int>(users_.size()); ++i)
                if (users_[static_cast<std::size_t>(i)].id == preferred)
                {
                    choose_import_account(i, feedback);
                    return;
                }
#endif
        std::vector<ui::ListItem> items;
        for (int i = 0; i < static_cast<int>(users_.size()); ++i)
        {
            const garlic::User &user = users_[static_cast<std::size_t>(i)];
            items.push_back(
                export_row(user.name.empty() ? user.id : user.name, "ID de usuario local: " + user.id, i));
        }
        account_users_.set_items(std::move(items));
        account_users_.set_focus(0);
        account_users_.set_active(true);
        account_users_.enter();
        Rect content = account_sheet_.content_rect();
        content.h -= 64;
        account_users_.set_bounds(content);
        account_sheet_.open(feedback);
    }

    void choose_import_account(int index, app::Feedback &feedback)
    {
        const auto *save = selected_save();
        if (!save || !save->usb || index < 0 || static_cast<std::size_t>(index) >= users_.size())
            return;
        const auto &user = users_[static_cast<std::size_t>(index)];
        import_uid_ = user.id;
        import_user_name_ = user.name.empty() ? user.id : user.name;
        if (!garlic::hkl::uid_valid(import_uid_))
            return;
        const auto matches = garlic::hkl::targets(all_saves_, *save, import_uid_);
        if (matches.size() > 1)
        {
            toasts_.push(ui::StatusKind::danger, "Destino ambiguo",
                         "Hay varias partidas coincidentes; no se escribira nada.", 6.0f);
            return;
        }
        import_overwrite_ = !matches.empty();
        std::string body = display_title(*save) + " / " + save->save_name +
                           "\nUsuario destino: " + import_user_name_ +
                           "\nJuego: " + save->title_id +
                           "\nCierra el juego antes de restaurar." +
                           (import_overwrite_ ? "\nYa existe una partida. Se recomienda guardar una copia interna antes de sustituirla."
                                              : "\nNo existe una partida coincidente.");
        account_sheet_.close(feedback);
        std::vector<ui::DialogButton> buttons{{"Cancelar", ui::ButtonKind::secondary, false}};
        if (import_overwrite_)
        {
            buttons.push_back({"Copia y restaurar", ui::ButtonKind::primary, false});
            buttons.push_back({"Sin copia", ui::ButtonKind::secondary, true});
        }
        else
            buttons.push_back({"Restaurar", ui::ButtonKind::primary, false});
        import_dialog_.open({import_overwrite_ ? ui::StatusKind::danger : ui::StatusKind::warning,
                             import_overwrite_ ? "Sustituir partida?" : "Restaurar partida?",
                             body, std::move(buttons), 0}, feedback);
    }

    void confirm_import(bool with_backup)
    {
        const auto *save = selected_save();
        if (!save || !save->usb || import_uid_.empty())
            return;
        import_dialog_.dismiss();
        selected_uid_ = import_uid_;
        garlic::Job job{garlic::JobType::import_save, save->index, save->title_id, -1,
                        garlic::UsbExportKind::decrypted_save, save->save_name, import_uid_};
        job.source_path = save->path;
        job.source_type = save->type;
        job.overwrite_confirmed = import_overwrite_;
        job.backup_before_restore = with_backup;
        start(job);
    }

    void set_page(Page page)
    {
        page_ = page;
        page_age_ = 0.0f;
        grid_.set_active(page == Page::library || page == Page::saves);
        actions_.set_active(page == Page::details);
        files_.set_active(page == Page::files);
        toasts_.style.anchor =
            page == Page::details ? ui::ToastAnchor::top_left : ui::ToastAnchor::top_right;
        const char *source = source_usb_ ? "Juegos USB" : "Juegos de consola";
        switch (page)
        {
        case Page::loading:
            crumbs_.set_path({"Biblioteca", "Conectando"});
            break;
        case Page::library:
            crumbs_.set_path({"Biblioteca", source});
            rebuild_grid();
            update_empty();
            grid_.enter();
            preview_.enter();
            break;
        case Page::saves:
            crumbs_.set_path({"Biblioteca", source, current_title_name()});
            rebuild_grid();
            update_empty();
            grid_.enter();
            preview_.enter();
            break;
        case Page::details:
            if (const garlic::Save *save = selected_save())
                crumbs_.set_path({"Biblioteca", source, current_title_name(), save->save_name});
            details_.enter();
            break;
        case Page::files:
            if (const garlic::Save *save = selected_save())
                crumbs_.set_path(
                    {"Biblioteca", source, current_title_name(), save->save_name, "Archivos"});
            empty_.title = "No se encontraron archivos";
            empty_.body = "La partida montada no contiene archivos en este nivel.";
            empty_.action = "Actualizar archivos";
            break;
        case Page::exporting:
            crumbs_.set_path({"Biblioteca", "Copia USB"});
            break;
        case Page::importing:
            crumbs_.set_path({"Biblioteca", "Restaurar desde USB"});
            break;
        case Page::error:
            crumbs_.set_path({"Biblioteca", "Problema de conexion"});
            break;
        }
        update_preview();
    }

    void start(const garlic::Job &job)
    {
        if (busy())
        {
            toasts_.push(ui::StatusKind::info, "Un momento",
                         "Finalizando la operacion actual de Garlic.");
            return;
        }
        if (job.type == garlic::JobType::startup)
        {
            set_page(Page::loading);
            loader_.set_stage(0, 0.0f);
        }
        else if (job.type == garlic::JobType::usb_export)
        {
            loader_.title = !job.batch.empty() ? "Copiando todos los datos del juego" : "Guardando copia ZIP";
            loader_.subtitle = "No cierres la aplicacion ni retires el USB durante la copia.";
            loader_.set_stages({{"Guardando copia", 1}});
            loader_.set_progress(-1.0f);
            export_sheet_.dismiss();
            set_page(Page::exporting);
            loader_.show(feedback_placeholder_);
        }
        else if (job.type == garlic::JobType::import_save)
        {
            loader_.title = "Restaurando partida";
            loader_.subtitle = "Comprobando usuario y copia previa. No retires el USB.";
            loader_.set_stages({{"Restaurando partida", 1}});
            loader_.set_progress(-1.0f);
            account_sheet_.dismiss();
            set_page(Page::importing);
            loader_.show(feedback_placeholder_);
        }
#if defined(__linux__)
        if (job.type != garlic::JobType::startup)
        {
            garlic::Result simulated;
            simulated.type = job.type;
            simulated.title_id = job.title_id;
            simulated.save_name = job.save_name;
            simulated.mounted_icon = job.mounted_icon;
            switch (job.type)
            {
            case garlic::JobType::refresh_saves:
                simulated.saves = all_saves_;
                simulated.message = "Save library refreshed";
                break;
            case garlic::JobType::mount:
            {
                const garlic::Save *save = selected_save();
                if (save != nullptr)
                {
                    simulated.mount.title_id = save->title_id;
                    simulated.mount.save_name = save->save_name;
                    simulated.mount.save_title = display_title(*save);
                    simulated.mount.mount = "/data/save_mnt/" + save->save_name;
                }
                simulated.mount.files = {{"sce_sys", true, 0},
                                         {"param.sfo", false, 1024},
                                         {"data.bin", false, 8192},
                                         { "checkpoint.dat",
                                           false,
                                           49152 }};
                simulated.files = simulated.mount.files;
                simulated.message = "Save mounted";
                break;
            }
            case garlic::JobType::refresh_files:
                simulated.files = {{"sce_sys", true, 0},
                                   {"param.sfo", false, 1024},
                                   {"data.bin", false, 8192},
                                   { "checkpoint.dat",
                                     false,
                                     49152 }};
                simulated.message = "File list refreshed";
                break;
            case garlic::JobType::unmount:
                simulated.message = "Save unmounted";
                break;
            case garlic::JobType::refresh_usb:
                simulated.usb_drives = {0};
                break;
            case garlic::JobType::usb_export:
            {
                simulated.batch_export=!job.batch.empty();
                simulated.batch_total=static_cast<int>(job.batch.size());
                simulated.batch_done=simulated.batch_total;
                simulated.original_detected=true;
                simulated.backup_verified=job.archive_backup;
                simulated.export_result.ok = true;
                simulated.export_result.copied =
                    job.export_kind == garlic::UsbExportKind::decrypted_save ? -1 : 1;
                simulated.export_result.path =
                    "/mnt/usb" + std::to_string(job.usb) + "/PS5/SAVEDATA/GARLIC/" + job.title_id +
                    (job.export_kind == garlic::UsbExportKind::decrypted_save ? "/" + job.save_name
                                                                              : "");
                simulated.mount_released =
                    job.export_kind != garlic::UsbExportKind::encrypted_title;
                simulated.message = "USB export complete";
                simulated.saves = all_saves_;
                if (job.export_kind == garlic::UsbExportKind::decrypted_save)
                {
                    if (const garlic::Save *save = selected_save())
                    {
                        garlic::Save exported = *save;
                        exported.usb = true;
                        exported.uid.clear();
                        exported.path = simulated.export_result.path;
                        exported.dir = exported.title_id + "_" + exported.save_name;
                        exported.index = 0;
                        for (const garlic::Save &candidate : simulated.saves)
                            exported.index = std::max(exported.index, candidate.index + 1);
                        const bool duplicate =
                            std::any_of(simulated.saves.begin(), simulated.saves.end(),
                                        [&](const garlic::Save &candidate) {
                                            return candidate.usb && candidate.path == exported.path;
                                        });
                        if (!duplicate)
                            simulated.saves.push_back(std::move(exported));
                    }
                }
                fixture_delay_ = 0.65f;
                break;
            }
            case garlic::JobType::load_icon:
            {
                std::string bytes;
                std::string error;
                if (!hui::save::read_file(std::string(HUI_SOURCE_DIR) +
                                              "/tests/fixtures/garlic-landscape-4k.png",
                                          &bytes))
                    simulated.error = "The fixture game photo could not be read";
                else if (!garlic::decode_png(bytes, &simulated.image, &error))
                    simulated.error = error;
                break;
            }
            case garlic::JobType::prepare_import:
                simulated.users = {{"10000000", "Test User"}, { "20000000", "Other User" }};
                simulated.saves = all_saves_;
                break;
            case garlic::JobType::import_save:
            {
                garlic::Save imported;
                if (const garlic::Save *save = selected_save())
                    imported = *save;
                imported.usb = false;
                imported.uid = job.account_id;
                imported.path = "/system/" + imported.save_name;
                imported.dir = imported.save_name;
                simulated.import_result.title_id = imported.title_id;
                simulated.import_result.dir_name = imported.save_name;
                simulated.import_result.main_title = display_title(imported);
                simulated.saves = all_saves_;
                std::erase_if(simulated.saves,
                              [&](const garlic::Save &candidate)
                              {
                                  return !candidate.usb && candidate.uid == job.account_id &&
                                         candidate.title_id == imported.title_id &&
                                         normalized_save_name(candidate.save_name) ==
                                             normalized_save_name(imported.save_name);
                              });
                simulated.saves.push_back(std::move(imported));
                simulated.mount_released = true;
                simulated.message = "Save imported";
                fixture_delay_ = 0.65f;
                break;
            }
            case garlic::JobType::startup:
                break;
            }
            results_.push_back(std::move(simulated));
        }
#else
        if (!worker_.start(job))
        {
            error_.title = "No se pudo iniciar Garlic";
            error_.body = "El trabajador en segundo plano no esta disponible. Cierra la aplicacion e intentalo de nuevo.";
            set_page(Page::error);
        }
#endif
    }

    void poll_results(float dt, app::Feedback &feedback)
    {
        garlic::Result result;
        while (worker_.try_result(&result))
            apply(result, feedback);
#if !defined(__linux__)
        (void)dt;
#endif
#if defined(__linux__)
        if (fixture_delay_ > 0.0f)
        {
            fixture_delay_ = std::max(0.0f, fixture_delay_ - dt);
            return;
        }
        if (!results_.empty())
        {
            garlic::Result next = std::move(results_.front());
            results_.pop_front();
            apply(next, feedback);
        }
#endif
    }

    void release_mount()
    {
        mounted_by_app_ = false;
        daemon_mounted_ = false;
        mounted_ = {};
        update_files({});
        if (!details_.items().empty())
            details_.item(static_cast<int>(details_.items().size()) - 1).value = "No";
    }

    void show_result(ui::StatusKind kind, const std::string& title, const std::string& body,
                     app::Feedback& feedback)
    {
        result_dialog_.open({kind, title, body, {{"Aceptar", ui::ButtonKind::primary, false}}, 0}, feedback);
    }

    std::string backup_summary(const garlic::Result& result) const
    {
        if(result.backup_path.empty()) return "";
        return std::string(result.backup_verified ? "\nCopia verificada: " : "\nArchivo NO verificado: ") +
            spaced_path(result.backup_path);
    }

    void apply(const garlic::Result &result, app::Feedback &feedback)
    {
        if (quitting_)
            return;
        if (result.mount_released)
        {
            release_mount();
            if (page_ == Page::files)
                set_page(Page::saves);
        }
        if (result.type == garlic::JobType::load_icon)
        {
            if (!result.mounted_icon && artwork_inflight_ == result.title_id)
                artwork_inflight_.clear();
            if (result.error.empty())
                apply_artwork(result);
            else
            {
                hui::sys::log("[Garlic] icon unavailable: %s", result.error.c_str());
                request_next_artwork();
            }
            return;
        }
        if (!result.error.empty())
        {
            if (result.type == garlic::JobType::refresh_usb)
            {
                show_usb_error(result.error);
                return;
            }
            if (result.type == garlic::JobType::usb_export)
            {
                set_page(Page::details);
                show_result(ui::StatusKind::danger, "No se pudo guardar",
                            result.error + backup_summary(result) +
                            (result.write_requested ? "\nComprueba si quedo una copia USB incompleta." : ""), feedback);
                return;
            }
            if (result.type == garlic::JobType::prepare_import ||
                result.type == garlic::JobType::import_save)
            {
                set_page(Page::details);
                std::string diagnostic = result.error;
                const auto pfs_note=garlic::hkl::pfs_failure_note(result.error,result.destination_existed);
                if(!pfs_note.empty())diagnostic += "\n"+pfs_note;
                show_result(ui::StatusKind::danger,
                            result.write_requested ? "Restauracion no confirmada" : "Restauracion cancelada",
                            diagnostic + backup_summary(result) +
                            (result.write_requested
                                ? "\nSe intento enviar la orden a Garlic. El estado de la partida no esta confirmado. No repitas la restauracion sin comprobarla."
                                : "\nNo se envio ninguna orden de restauracion."), feedback);
                return;
            }
            error_.title = "Fallo en la operacion de Garlic";
            error_.body = result.error;
            set_page(Page::error);
            toasts_.push(ui::StatusKind::danger, "Operacion fallida", result.error, 6.0f);
            return;
        }
        switch (result.type)
        {
        case garlic::JobType::startup:
            daemon_mounted_ = result.daemon_mounted;
            users_ = result.users;
#if defined(__linux__)
            selected_uid_ = garlic::hkl::selected_user(users_, result.account_id);
#else
            selected_uid_ = garlic::hkl::selected_user(users_, initial_console_user());
#endif
            update_saves(result.saves);
            loader_.set_stage(1, 1.0f);
            set_page(Page::library);
#if !defined(__linux__)
            if(!lan_.start())hui::sys::log("[HiddenKernel] LAN discovery port unavailable");
#endif
            if (selected_uid_.empty())
                show_result(ui::StatusKind::warning, "Usuario no confirmado",
                            "No se pudo identificar una cuenta unica. Selecciona tu usuario con L1/R1 antes de copiar.", feedback);
            else if (!result.started_daemon)
                show_result(ui::StatusKind::warning, "Motor Garlic ya iniciado",
                            "Se ha reutilizado un servicio Garlic existente. Su version no esta confirmada. "
                            "No presupongas que es el motor incluido en esta compilacion." +
                            std::string(result.daemon_mounted ? "\nHay un montaje activo. No copies ni restaures." : "") +
                            "\nPara una prueba de restauracion, registra primero que motor esta activo.", feedback);
            else
                toasts_.push(result.daemon_mounted ? ui::StatusKind::warning : ui::StatusKind::success,
                             "Biblioteca preparada",
                             result.daemon_mounted ? "Hay un montaje activo. Cierralo antes de copiar o restaurar."
                                                   : "Usuario: " + selected_user_name());
            break;
        case garlic::JobType::refresh_saves:
            update_saves(result.saves);
            toasts_.push(ui::StatusKind::success, result.message);
            break;
        case garlic::JobType::mount:
            mounted_ = result.mount;
            mounted_by_app_ = true;
            daemon_mounted_ = true;
            for (int i = 0; i < static_cast<int>(saves_.size()); ++i)
            {
                const garlic::Save &save = saves_[static_cast<std::size_t>(i)];
                if (save.title_id == mounted_.title_id && save.save_name == mounted_.save_name)
                {
                    selected_ = i;
                    grid_.set_focus(i);
                    update_preview();
                    update_palette();
                    break;
                }
            }
            update_files(result.files);
            set_page(Page::files);
            start({garlic::JobType::load_icon, -1, mounted_.title_id, -1,
                   garlic::UsbExportKind::decrypted_save, mounted_.save_name, "", true});
            break;
        case garlic::JobType::refresh_files:
            update_files(result.files);
            toasts_.push(ui::StatusKind::success, result.message);
            break;
        case garlic::JobType::unmount:
            release_mount();
            set_page(Page::saves);
            toasts_.push(ui::StatusKind::success, result.message);
            break;
        case garlic::JobType::refresh_usb:
            show_usb_drives(result.usb_drives);
            break;
        case garlic::JobType::usb_export:
        {
            if (!result.saves.empty())
                update_saves(result.saves);
            set_page(Page::saves);
            const garlic::UsbExport &exported = result.export_result;
            if(result.batch_export)
            {
                const bool complete=exported.ok&&result.batch_done==result.batch_total;
                std::string body=std::to_string(result.batch_done)+"/"+std::to_string(result.batch_total)+" copias confirmadas.\nDestino: "+spaced_path(exported.path);
                if(!complete)body+="\n"+result.message+"\nSe ha detenido el lote.";
                body+=result.original_detected?"\nTodos los originales siguen en memoria interna.":"\nOriginales sin confirmar: revisa la biblioteca.";
                body+="\nZIP de seguridad; no son copias portatiles.";
                show_result(complete?ui::StatusKind::success:ui::StatusKind::warning,
                            complete?"Copia completa del juego":"Copia parcial del juego",body,feedback);
                refresh_after_result_=true;
                break;
            }
            const bool failed = !exported.ok || exported.failed > 0 || exported.copied == 0;
            const bool uncertain = (result.backup_verified&&!result.original_detected) || (result.portable_export && (!result.portable_detected || !result.mount_released));
            std::string body = "Destino: "+spaced_path(exported.path);
            if(result.backup_verified)
                body+=result.original_detected?"\nOriginal localizado en memoria interna.":"\nOriginal sin confirmar: revisa la biblioteca.";
            if (exported.copied >= 0)
                body += "\nCopiadas: " + std::to_string(exported.copied) +
                        " / Fallos: " + std::to_string(exported.failed);
            body += result.backup_verified ? "\nZIP verificado mediante CRC."
                                          : "\nResultado comunicado por Garlic; no se ha verificado el contenido.";
            if (result.portable_export)
            {
                body += result.portable_detected ? "\nCopia localizada en el USB seleccionado."
                                                : "\nNo se ha podido localizar una copia unica en el USB.";
                if (!result.mount_released)
                    body += "\nDesmontaje sin confirmar; comprueba el estado antes de retirar el USB.";
                if (!failed && !uncertain)
                    body += "\nConecta el USB en la otra PS5, abre HiddenKernel Save Manager, elige USB y Restaurar. Conserva el original.";
            }
            show_result(failed || uncertain ? ui::StatusKind::warning : ui::StatusKind::success,
                        failed ? "Copia parcial" : uncertain ? "Copia sin confirmar" : "Copia terminada", body, feedback);
            refresh_after_result_ = true;
            break;
        }
        case garlic::JobType::load_icon:
            break;
        case garlic::JobType::prepare_import:
            update_saves(result.saves);
            show_import_accounts(result, feedback);
            break;
        case garlic::JobType::import_save:
        {
            if (!result.saves.empty())
                update_saves(result.saves);
            set_page(Page::saves);
            std::string body =
                (result.import_result.main_title.empty() ? result.import_result.title_id
                                                         : result.import_result.main_title) +
                " / " + result.import_result.dir_name;
            body += backup_summary(result);
            if (!result.import_result.warning.empty())
                body += "\n" + result.import_result.warning;
            body += "\nGarlic acepto la orden y la partida aparece en la biblioteca, pero esto no valida que el juego pueda cargarla. Compruebala dentro del juego antes de borrar copias.";
            show_result(ui::StatusKind::warning, "Restauracion pendiente de validar", body, feedback);
            break;
        }
        }
    }

    bool source_matches(const garlic::Save &save) const
    {
        return save.usb == source_usb_ &&
               (save.usb || selected_uid_.empty() || save.uid == selected_uid_);
    }

    void update_empty()
    {
        if (page_ == Page::library)
            empty_.title = source_usb_ ? "No hay juegos en el USB" : "No hay juegos en la consola";
        else
            empty_.title =
                source_usb_ ? "No hay partidas de este juego en el USB" : "No hay partidas de este juego en la consola";
        empty_.body = source_usb_ ? "Conecta un USB con copias Garlic y actualiza. Cuadrado vuelve a las partidas de la consola."
                                  : "No hay partidas para este usuario. L1 y R1 cambian de usuario; Cuadrado muestra las copias USB.";
        empty_.action = "Actualizar biblioteca";
    }

    void rebuild_grid()
    {
        const bool save_view =
            page_ == Page::saves || page_ == Page::details || page_ == Page::files;
        std::vector<ui::CardItem> cards;
        cards.reserve(save_view ? saves_.size() : titles_.size());
        if (save_view)
        {
            for (const garlic::Save &save : saves_)
            {
                ui::CardItem card;
                card.title = garlic::hkl::save_label(save);
                card.subtitle = garlic::hkl::location_label(save);
                if (garlic::hkl::system_backup(save))
                    card.subtitle += " · Respaldo del sistema";
                card.badge = save.usb ? "USB" : uppercase(save.type);
                card.top = save.type == "ps4" ? Color::rgb(0x59467f) : Color::rgb(0x28567b);
                card.bottom = save.type == "ps4" ? Color::rgb(0x282448) : Color::rgb(0x172d4c);
                card.accent = save.type == "ps4" ? Color::rgb(0xb8a1ed) : kBlue;
                card.texture = artwork_for(save);
                card.image_aspect = artwork_aspect_for(save);
                card.tag = save.index;
                cards.push_back(std::move(card));
            }
        }
        else
        {
            for (const TitleEntry &title : titles_)
            {
                const bool ps4 = title.type == "ps4";
                ui::CardItem card;
                card.title = title.name;
                card.subtitle = std::to_string(title.console_saves - title.console_backups) + " partidas · " +
                                std::to_string(title.console_backups) + " respaldos · " +
                                std::to_string(title.usb_saves) + " USB";
                card.badge = source_usb_ ? "USB" : uppercase(title.type);
                card.top = ps4 ? Color::rgb(0x59467f) : Color::rgb(0x28567b);
                card.bottom = ps4 ? Color::rgb(0x282448) : Color::rgb(0x172d4c);
                card.accent = ps4 ? Color::rgb(0xb8a1ed) : kBlue;
                card.texture = artwork_for_title(title.id);
                card.image_aspect = artwork_aspect_for_title(title.id);
                cards.push_back(std::move(card));
            }
        }
        grid_.set_items(std::move(cards));
        grid_.set_focus(save_view ? selected_ : selected_title_index_);
    }

    void update_saves(const std::vector<garlic::Save> &saves)
    {
        const int previous_index = selected_;
        std::string previous_path;
        if (const garlic::Save *save = selected_save())
            previous_path = save->path;
        all_saves_ = saves;
        titles_.clear();
        for (const garlic::Save &save : all_saves_)
        {
            if (!save.usb && !selected_uid_.empty() && save.uid != selected_uid_)
                continue;
            auto found = std::find_if(titles_.begin(), titles_.end(), [&](const TitleEntry &title)
                                      { return title.id == save.title_id; });
            if (found == titles_.end())
            {
                TitleEntry title;
                title.id = save.title_id;
                title.name = display_title(save);
                title.type = save.type;
                titles_.push_back(std::move(title));
                found = std::prev(titles_.end());
            }
            if (save.usb)
                ++found->usb_saves;
            else
            {
                ++found->console_saves;
                if (garlic::hkl::system_backup(save))
                    ++found->console_backups;
            }
        }
        std::erase_if(titles_, [&](const TitleEntry &title)
                      { return source_usb_ ? title.usb_saves == 0 : title.console_saves == 0; });
        std::sort(titles_.begin(), titles_.end(),
                  [](const TitleEntry &left, const TitleEntry &right) {
                      return left.name != right.name ? left.name < right.name : left.id < right.id;
                  });
        if (titles_.empty())
        {
            selected_title_index_ = 0;
            if (page_ == Page::library)
                selected_title_.clear();
        }
        else
        {
            int index = 0;
            for (int i = 0; i < static_cast<int>(titles_.size()); ++i)
                if (titles_[static_cast<std::size_t>(i)].id == selected_title_)
                    index = i;
            selected_title_index_ = std::clamp(index, 0, static_cast<int>(titles_.size()) - 1);
            if (page_ == Page::library)
                selected_title_ = titles_[static_cast<std::size_t>(selected_title_index_)].id;
        }
        saves_.clear();
        hidden_backups_ = 0;
        const bool has_normal = std::any_of(all_saves_.begin(), all_saves_.end(), [&](const garlic::Save& save){
            return save.title_id == selected_title_ && source_matches(save) && !garlic::hkl::system_backup(save);
        });
        for (const garlic::Save &save : all_saves_)
            if (save.title_id == selected_title_ && source_matches(save))
            {
                if (garlic::hkl::visible_save(save,show_backups_,has_normal))
                    saves_.push_back(save);
                else
                    ++hidden_backups_;
            }
        std::sort(saves_.begin(), saves_.end(),
                  [](const garlic::Save &left, const garlic::Save &right)
                  {
                      const bool lb=garlic::hkl::system_backup(left), rb=garlic::hkl::system_backup(right);
                      if (lb!=rb) return !lb;
                      if (left.save_name!=right.save_name) return left.save_name < right.save_name;
                      return left.path < right.path;
                  });
        selected_ = 0;
        if (previous_index >= 0)
            for (int i = 0; i < static_cast<int>(saves_.size()); ++i)
                if (!previous_path.empty() && saves_[static_cast<std::size_t>(i)].path == previous_path)
                {
                    selected_ = i;
                    break;
                }
        rebuild_grid();
        update_empty();
        const char *source = source_usb_ ? "Juegos USB" : "Juegos de consola";
        if (page_ == Page::library)
            crumbs_.set_path({"Biblioteca", source});
        else if (page_ == Page::saves)
            crumbs_.set_path({"Biblioteca", source, current_title_name()});
        update_preview();
        update_palette();
        queue_artwork();
    }

    void update_preview()
    {
        if (page_ == Page::library)
        {
            const TitleEntry *title = selected_title();
            if (title == nullptr)
            {
                preview_.set_items({});
                return;
            }
            const bool artwork = artwork_for_title(title->id) != 0;
            preview_.set_bounds({1184, artwork ? 514.0f : 458.0f, 616, artwork ? 228.0f : 284.0f});
            preview_.set_items({
                detail("ID del juego", title->id),
                detail("Partidas de consola", std::to_string(title->console_saves - title->console_backups)),
                detail("Respaldos del sistema", std::to_string(title->console_backups)),
                detail("Copias USB", std::to_string(title->usb_saves)),
                detail("Abrir", "X: Ver partidas"),
            });
            preview_.enter();
            return;
        }
        const garlic::Save *save = selected_save();
        if (save == nullptr)
        {
            preview_.set_items({});
            return;
        }
        const bool artwork = artwork_for(*save) != 0;
        preview_.set_bounds({1184, artwork ? 514.0f : 458.0f, 616, artwork ? 228.0f : 284.0f});
        preview_.set_items({
            detail("ID del juego", save->title_id),
            detail("Formato", uppercase(save->type)),
            detail("Ubicacion", garlic::hkl::location_label(*save)),
            detail("Tipo de partida", garlic::hkl::system_backup(*save) ? "Respaldo del sistema" : "Guardado normal"),
        });
        preview_.enter();
    }

    void update_palette()
    {
        const garlic::Save *save = selected_save();
        const TitleEntry *title = current_title();
        const bool ps4 =
            save != nullptr ? save->type == "ps4" : title != nullptr && title->type == "ps4";
        palette_[0].target(Color::rgb(0x0b1020));
        palette_[1].target(ps4 ? Color::rgb(0x352145) : Color::rgb(0x1a274b));
        palette_[2].target(ps4 ? Color::rgb(0x3e346c) : Color::rgb(0x1a506c));
        palette_[3].target(ps4 ? Color::rgb(0x705286) : Color::rgb(0x56528c));
    }

    std::string selected_user_name() const
    {
        if (selected_uid_.empty())
            return "All users";
        for (const garlic::User &user : users_)
            if (user.id == selected_uid_)
                return user.name.empty() ? user.id : user.name;
        return selected_uid_;
    }

    void cycle_user(int direction, app::Feedback &feedback)
    {
        if (users_.size() < 2)
            return;
        if (busy())
        {
            toasts_.push(ui::StatusKind::info, "Un momento",
                         "Finalizando la operacion actual de Garlic.");
            return;
        }
        int current = 0;
        for (int i = 0; i < static_cast<int>(users_.size()); ++i)
            if (users_[static_cast<std::size_t>(i)].id == selected_uid_)
                current = i;
        const int count = static_cast<int>(users_.size());
        current = (current + direction + count) % count;
        selected_uid_ = users_[static_cast<std::size_t>(current)].id;
        selected_ = -1;
        if (page_ == Page::library)
        {
            selected_title_index_ = 0;
            selected_title_.clear();
        }
        grid_.set_focus(0);
        feedback.play(audio::Cue::focus);
        start({garlic::JobType::refresh_saves});
    }

    void cycle_source(app::Feedback &feedback)
    {
        if (busy())
        {
            toasts_.push(ui::StatusKind::info, "Un momento",
                         "Finalizando la operacion actual de Garlic.");
            return;
        }
        source_usb_ = !source_usb_;
        selected_ = -1;
        if (page_ == Page::library)
        {
            selected_title_index_ = 0;
            selected_title_.clear();
        }
        feedback.play(audio::Cue::focus);
        start({garlic::JobType::refresh_saves});
    }

    void open_title(app::Feedback &feedback)
    {
        selected_title_index_ = grid_.focus();
        const TitleEntry *title = selected_title();
        if (title == nullptr)
            return;
        selected_title_ = title->id;
        show_backups_ = false;
        selected_ = 0;
        update_saves(all_saves_);
        set_page(Page::saves);
        feedback.play(audio::Cue::select);
    }

    void cycle_account(int direction, app::Feedback &feedback)
    {
        if (users_.empty())
            return;
        const int count = static_cast<int>(users_.size());
        const int current = std::clamp(account_users_.focus(), 0, count - 1);
        account_users_.set_focus((current + direction + count) % count, false);
        feedback.play(audio::Cue::focus);
    }

    void open_details(app::Feedback &feedback)
    {
        garlic::Save *save = nullptr;
        if (grid_.focus() >= 0 && static_cast<std::size_t>(grid_.focus()) < saves_.size())
            save = &saves_[static_cast<std::size_t>(grid_.focus())];
        if (save == nullptr)
            return;
        selected_ = grid_.focus();
        details_.set_items({
            detail("Informacion de la partida", "", true),
            detail("Nombre interno", save->save_name),
            detail("ID del juego", save->title_id),
            detail("Formato", uppercase(save->type)),
            detail("Ubicacion", garlic::hkl::location_label(*save)),
            detail("Tipo de partida", garlic::hkl::system_backup(*save) ? "Respaldo del sistema" : "Guardado normal"),
            detail("Montada", mounted_by_app_ ? "Si" : "No"),
        });
        actions_.set_items({
            {"Ver archivos (avanzado)", busy(), false, 0},
            {save->usb ? "Restaurar partida" : "Guardar copia", busy(), false, 1},
        });
#if defined(__linux__)
        actions_.set_focus(0);
#else
        actions_.set_focus(1);
#endif
        set_page(Page::details);
        feedback.play(audio::Cue::select);
    }

    void run_action(int action, app::Feedback &feedback)
    {
        const garlic::Save *save = selected_save();
        if (save == nullptr)
            return;
        if (busy())
        {
            toasts_.push(ui::StatusKind::info, "Un momento",
                         "Finalizando la operacion actual de Garlic.");
            return;
        }
        if (action == 0)
            start({garlic::JobType::mount, save->index, {}});
        else if (action == 1 && save->usb)
            start({garlic::JobType::prepare_import});
        else if (action == 1)
            show_export_options(feedback);
    }

    void update_files(const std::vector<garlic::FileEntry> &files)
    {
        file_count_ = static_cast<int>(files.size());
        std::vector<ui::TableRow> rows;
        rows.reserve(files.size());
        int id = 0;
        for (const garlic::FileEntry &file : files)
        {
            ui::TableRow row;
            row.id = id++;
            row.cells = {{file.name},
                         {file.directory ? "Carpeta" : "Archivo"},
                         {file.directory ? std::string("—") : format_size(file.size),
                          static_cast<double>(file.size)}};
            rows.push_back(std::move(row));
        }
        files_.set_rows(std::move(rows));
    }

    void begin_quit(app::Feedback &feedback)
    {
        if (quitting_)
            return;
        quitting_ = true;
        lan_.stop();
        export_sheet_.dismiss();
        account_sheet_.dismiss();
        import_dialog_.dismiss();
        result_dialog_.dismiss();
        loader_.title = "Cerrando HiddenKernel Saves";
        loader_.subtitle = "Finalizando operaciones y desmontando partidas abiertas aqui";
        loader_.set_stages({{"Cierre seguro", 1}});
        loader_.set_progress(-1.0f);
        loader_.show(feedback);
    }

    void draw_header(gfx::DrawList &list) const
    {
        garlic_mark(list, 124, 102, 56, kAccent, logo_texture_);
        ui::text(list, context_.fonts.display, "HiddenKernel Saves", 178, 106, 50, kInk);
        ui::text(list, context_.fonts.regular, "Tus partidas guardadas", 180, 144, 22,
                 kMuted);
        ui::text(list, context_.fonts.regular, lan_.active() ? "LAN: "+std::to_string(lan_.peers().size())+" PS5 · Panel tactil" : "LAN no disponible",
                 180, 175, 20, kMuted);
        list.circle(1516, 102, 5, busy() ? kAccent : Color::rgb(0x75d5ae));
        ui::text(
            list, context_.fonts.semibold,
            context_.fonts.semibold.font->fit(busy() ? "TRABAJANDO" : selected_user_name(), 18, 272),
            kRight, 110, 18, kMuted, gfx::Align::right, 1.2f);
    }

    void draw_selection_panel(ui::Canvas &canvas) const
    {
        gfx::DrawList &list = canvas.list;
        ui::Painter paint(list, context_.fonts, theme_);
        paint.panel({1160, 250, 664, 670});
        if (page_ == Page::library)
        {
            const TitleEntry *title = selected_title();
            if (title == nullptr)
                return;
            const std::uint32_t texture = artwork_for_title(title->id);
            const float aspect = artwork_aspect_for_title(title->id);
            if (texture != 0)
            {
                const Rect art{1196, 278, 192, 108};
                list.image(texture, art, ui::cover_uv(gfx::kFullUv, aspect, art),
                           Color::rgb(0xffffff), 16);
                ui::text(list, context_.fonts.semibold, "JUEGO SELECCIONADO", 1412, 310, 17, kAccent,
                         gfx::Align::left, 2.6f);
            }
            else
            {
                ui::text(list, context_.fonts.semibold, "JUEGO SELECCIONADO", 1196, 304, 17, kAccent,
                         gfx::Align::left, 2.6f);
            }
            ui::text(list, context_.fonts.display,
                     context_.fonts.display.font->fit(title->name, 38, 592), 1196,
                     texture != 0 ? 440 : 372, 38, kInk);
            ui::text(list, context_.fonts.regular,
                     std::to_string(title->console_saves - title->console_backups) + " partidas · " +
                         std::to_string(title->console_backups) + " respaldos · " +
                         std::to_string(title->usb_saves) + " USB",
                     1196, texture != 0 ? 484 : 416, 24, kMuted);
            preview_.draw(canvas);
            list.rounded_rect({1196, 794, 592, 1}, 0, kMuted.with_alpha(0.18f));
            ui::text(list, context_.fonts.regular, "X: Ver partidas del juego", 1196, 844,
                     23, kInk);
            ui::text(list, context_.fonts.regular,
                     std::to_string(titles_.size()) +
                         (titles_.size() == 1 ? " juego en esta vista" : " juegos en esta vista"),
                     1196, 884, 21, kMuted);
            return;
        }
        const garlic::Save *save = selected_save();
        if (save == nullptr)
            return;
        const std::uint32_t texture = artwork_for(*save);
        if (texture != 0)
        {
            const Rect art{1196, 278, 192, 108};
            list.image(texture, art, ui::cover_uv(gfx::kFullUv, artwork_aspect_for(*save), art),
                       Color::rgb(0xffffff), 16);
            ui::text(list, context_.fonts.semibold, "PARTIDA SELECCIONADA", 1412, 310, 17, kAccent,
                     gfx::Align::left, 2.6f);
        }
        else
        {
            ui::text(list, context_.fonts.semibold, "PARTIDA SELECCIONADA", 1196, 304, 17, kAccent,
                     gfx::Align::left, 2.6f);
        }
        ui::text(list, context_.fonts.display,
                 context_.fonts.display.font->fit(display_title(*save), 38, 592), 1196,
                 texture != 0 ? 440 : 372, 38, kInk);
        ui::text(list, context_.fonts.regular,
                 context_.fonts.regular.font->fit(garlic::hkl::save_label(*save), 24, 592), 1196,
                 texture != 0 ? 484 : 416, 24, kMuted);
        preview_.draw(canvas);
        list.rounded_rect({1196, 794, 592, 1}, 0, kMuted.with_alpha(0.18f));
        ui::text(list, context_.fonts.regular, "X: Gestionar partida", 1196, 844, 23,
                 kInk);
        ui::text(list, context_.fonts.regular,
                 std::to_string(saves_.size()) + " visibles" +
                     (hidden_backups_ ? " · " + std::to_string(hidden_backups_) + " respaldos ocultos (R2)" : ""),
                 1196, 884, 21, kMuted);
    }

    void draw_save_hero(ui::Canvas &canvas) const
    {
        const garlic::Save *save = selected_save();
        if (save == nullptr)
            return;
        gfx::DrawList &list = canvas.list;
        const bool ps4 = save->type == "ps4";
        list.gradient_rect({kMargin, 250, 1008, 670}, 24,
                           ps4 ? Color::rgb(0x59467f) : Color::rgb(0x28567b),
                           ps4 ? Color::rgb(0x282448) : Color::rgb(0x172d4c));
        list.circle(600, 472, 166, Color::rgb(0xffffff, 0.045f));
        list.circle(600, 472, 134, Color::rgb(0xffffff, 0.04f));
        const std::uint32_t texture = artwork_for(*save);
        if (texture != 0)
        {
            const Rect art{136, 348, 576, 324};
            list.image(texture, art, ui::cover_uv(gfx::kFullUv, artwork_aspect_for(*save), art),
                       Color::rgb(0xffffff), 20);
        }
        else
        {
            garlic_mark(list, 600, 474, 208, kAccent.with_alpha(0.85f), logo_texture_);
        }
        ui::text(list, context_.fonts.semibold, "RESUMEN DE LA PARTIDA", 132, 304, 17, kAccent,
                 gfx::Align::left, 2.4f);
        ui::text(list, context_.fonts.display,
                 context_.fonts.display.font->fit(display_title(*save), 46, 920), 132, 720, 46,
                 kInk);
        ui::text(list, context_.fonts.regular,
                 context_.fonts.regular.font->fit(save->save_name, 27, 920), 132, 772, 27, kMuted);
        ui::text(list, context_.fonts.mono, save->title_id, 132, 844, 23, kBlue);
        ui::text(list, context_.fonts.regular,
                 daemon_mounted_ ? "Garlic tiene una partida montada" : "Sin montar", 132, 884, 21,
                 kMuted);
    }

    void draw_mount_summary(ui::Canvas &canvas) const
    {
        gfx::DrawList &list = canvas.list;
        ui::Painter paint(list, context_.fonts, theme_);
        paint.panel({kMargin, 242, 1728, 104});
        ui::text(list, context_.fonts.semibold,
                 context_.fonts.semibold.font->fit(mounted_.save_title, 26, 1000), 128, 286, 26,
                 kInk);
        ui::text(list, context_.fonts.regular,
                 context_.fonts.regular.font->fit(mounted_.mount, 20, 1110), 128, 320, 20, kMuted);
        list.circle(1748, 284, 6, Color::rgb(0x75d5ae));
        ui::text(list, context_.fonts.semibold, "MONTADA", 1726, 292, 18, kAccent,
                 gfx::Align::right, 1.6f);
    }

    void draw_hints(gfx::DrawList &list, std::initializer_list<ui::Hint> hints) const
    {
        std::vector<ui::Hint> copy(hints);
        ui::draw_hints(list, context_.fonts, ui::GlyphStyle::dark(), copy.data(),
                       static_cast<int>(copy.size()), kRight, true);
    }

#if defined(__linux__)
    static std::vector<garlic::Save> fixtures()
    {
        return {
            {0, "PPSA10001", "autosave", "/save/a", "a", "Circuit Valley", "ps5", false, false,
             "10000000"},
            {1, "PPSA10002", "chapter-2", "/save/b", "b", "Starfarer", "ps5", true, false,
             "10000000"},
            {2, "CUSA10003", "slot-1", "/save/c", "c", "Moonlight Tactics", "ps4", false, true,
             "10000000"},
            {3, "PPSA10001", "manual-save", "/save/d", "d", "Circuit Valley", "ps5", false, false,
             "10000000"},
            {4, "CUSA10003", "slot-1", "/save/other", "slot-1", "Moonlight Tactics", "ps4", false,
             false, "20000000"},
        };
    }
#endif

    app::Context &context_;
    ui::Theme theme_;
    Page page_ = Page::loading;
    float clock_ = 0.0f;
    float page_age_ = 0.0f;
    int selected_ = 0;
    int selected_title_index_ = 0;
    int file_count_ = 0;
    bool mounted_by_app_ = false;
    bool daemon_mounted_ = false;
    bool quitting_ = false;
    bool source_usb_ = false;
    bool export_drives_ = false;
    bool pending_archive_ = false;
    std::vector<garlic::Save> pending_batch_;
    bool show_backups_ = false;
    int hidden_backups_ = 0;
    bool refresh_after_result_ = false;
    bool import_overwrite_ = false;
    float fixture_delay_ = 0.0f;
    garlic::Mount mounted_{};
    std::string selected_title_;
    std::vector<TitleEntry> titles_;
    std::vector<garlic::Save> all_saves_;
    std::vector<garlic::Save> saves_;
    std::deque<garlic::Save> pending_artwork_;
    std::string artwork_inflight_;
    std::unordered_map<std::string,std::string> title_artwork_fallback_;
    std::vector<garlic::User> users_;
    std::string selected_uid_;
    std::string import_uid_;
    std::string import_user_name_;
    std::unordered_map<std::string, std::uint32_t> artwork_;
    std::unordered_map<std::string, float> artwork_aspects_;
    std::uint32_t logo_texture_ = 0;
    garlic::hkl::LanDiscovery lan_;
    garlic::Worker worker_;
    std::deque<garlic::Result> results_;
    app::Feedback feedback_placeholder_{};
    ui::LoadingScreen loader_;
    ui::GridView grid_;
    ui::DetailList preview_;
    ui::DetailList details_;
    ui::ButtonGroup actions_;
    ui::Table files_;
    ui::EmptyState empty_;
    ui::EmptyState error_;
    ui::Breadcrumb crumbs_;
    ui::ToastStack toasts_;
    ui::Sheet export_sheet_;
    ui::ListView export_options_;
    ui::Sheet account_sheet_;
    ui::ListView account_users_;
    ui::Dialog import_dialog_;
    ui::Dialog result_dialog_;
    ui::SpringColor palette_[4];
};

} // namespace

std::unique_ptr<app::Concept> make_garlic(app::Context &context)
{
    return std::make_unique<Garlic>(context);
}

} // namespace hui::concepts
