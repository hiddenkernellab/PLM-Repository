// HiddenKernel Save Manager — safe backup primitives for user-owned save data.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "garlic/protocol.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <ctime>
#include <fcntl.h>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace garlic::hkl {

inline bool uid_valid(std::string_view s) {
    return s.size()==8 && std::all_of(s.begin(),s.end(),[](char c){
        return (c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F');
    });
}
inline std::string slot(std::string_view s) {
    return std::string(s.starts_with("sdimg_") ? s.substr(6) : s);
}
// Garlic's backup flag marks the entry itself as a system backup.
inline bool system_backup(const Save& s) {
    return s.backup || slot(s.save_name).starts_with("sce_bu_");
}
inline std::string save_label(const Save& s) {
    auto name=slot(s.save_name);
    const bool backup=system_backup(s);
    if(name.starts_with("sce_bu_"))name.erase(0,7);
    std::string label=name;
    if(name=="sce_sdmemory")label="Memoria del juego";
    else if(name.starts_with("SAVEDATASARC") && name.size()>12) {
        const auto suffix=name.substr(12);
        if(std::all_of(suffix.begin(),suffix.end(),[](char c){return c>='0'&&c<='9';}))
            label="Archivo de guardado "+suffix;
    }
    return backup?"Respaldo: "+label:label;
}
inline bool visible_save(const Save& s,bool show_backups,bool has_normal) {
    return s.usb || show_backups || !has_normal || !system_backup(s);
}
inline std::string selected_user(const std::vector<User>& users, std::string_view preferred) {
    if (uid_valid(preferred) && std::count_if(users.begin(),users.end(),[&](const User& u){
        return u.id==preferred;
    })==1) return std::string(preferred);
    if (users.size()==1 && uid_valid(users.front().id)) return users.front().id;
    return {};
}
inline const Save* source(const std::vector<Save>& saves, std::string_view path,
                          std::string_view title,std::string_view name,std::string_view type,
                          bool usb,std::string_view uid={}) {
    if (path.empty() || title.empty() || name.empty() || type.empty()) return nullptr;
    const Save* found=nullptr;
    for (const auto& s:saves) {
        if (s.path==path && s.title_id==title && s.save_name==name &&
            s.type==type && s.usb==usb && (usb || s.uid==uid)) {
            if (found) return nullptr;
            found=&s;
        }
    }
    return found;
}
inline std::vector<const Save*> targets(const std::vector<Save>& saves,const Save& src,
                                        std::string_view uid) {
    std::vector<const Save*> out;
    for (const auto& s:saves)
        if (!s.usb && s.uid==uid && s.title_id==src.title_id && s.type==src.type &&
            slot(s.save_name)==slot(src.save_name)) out.push_back(&s);
    return out;
}
// Re-list the selected USB after an export. This checks identity and visibility,
// not payload integrity or whether another console can load the save.
inline std::size_t portable_matches(const std::vector<Save>& saves,const Save& src,int usb) {
    if (usb<0 || usb>7 || src.title_id.empty() || src.save_name.empty() || src.type.empty())
        return 0;
    const auto prefix="/mnt/usb"+std::to_string(usb)+"/";
    return std::count_if(saves.begin(),saves.end(),[&](const Save& s){
        return s.usb && s.path.starts_with(prefix) && s.title_id==src.title_id &&
            s.type==src.type && slot(s.save_name)==slot(src.save_name);
    });
}
inline std::vector<Save> title_batch(const std::vector<Save>& saves,std::string_view title,std::string_view uid) {
    std::vector<Save> out;
    if(title.empty() || !uid_valid(uid))return out;
    for(const auto& save:saves)
        if(!save.usb && save.uid==uid && save.title_id==title) {
            if(save.path.empty()||save.save_name.empty()||save.type.empty()||
                std::any_of(out.begin(),out.end(),[&](const Save& x){return x.path==save.path;}))return {};
            out.push_back(save);
        }
    std::sort(out.begin(),out.end(),[](const Save& a,const Save& b){
        if(system_backup(a)!=system_backup(b))return !system_backup(a);
        return a.path<b.path;
    });
    return out;
}
inline bool original_present(const std::vector<Save>& saves,const Save& original) {
    return source(saves,original.path,original.title_id,original.save_name,original.type,false,original.uid)!=nullptr;
}
inline std::string location_label(const Save& save) {
    if(!save.usb)return "Memoria interna (original)";
    for(int i=0;i<8;++i)
        if(save.path.starts_with("/mnt/usb"+std::to_string(i)+"/"))return "USB "+std::to_string(i)+" (copia)";
    return "USB (copia)";
}
inline std::string pfs_failure_note(std::string_view error,bool destination_existed) {
    if(error.find("Format PFS failed: 0xffffffe7")==std::string_view::npos)return {};
    return std::string("Error PFS conocido en firmwares bajos. ")+
        (destination_existed
            ? "Ya existia una partida de destino; su ausencia no explica este intento."
            : "No existia una partida de destino, pero Garlic crea siempre un contenedor PFS temporal antes de instalarla.")+
        " No reintentes: conserva el USB y la copia original; esta restauracion requiere validar el motor en este firmware.";
}
inline std::uint16_t u16(std::string_view s,std::size_t p) {
    return std::uint16_t(static_cast<unsigned char>(s[p])) |
           (std::uint16_t(static_cast<unsigned char>(s[p+1]))<<8);
}
inline std::uint32_t u32(std::string_view s,std::size_t p) {
    return std::uint32_t(u16(s,p)) | (std::uint32_t(u16(s,p+2))<<16);
}
// Bounded structural ZIP check (not decryption or an assertion of restorability).
// ZIP64/multi-disk archives are deliberately rejected by this initial version.
inline bool zip_structure(std::string_view s) {
    if (s.size()<22 || s.substr(0,4)!=std::string_view("PK\x03\x04",4)) return false;
    const auto min=s.size()>65557?s.size()-65557:0;
    for (std::size_t e=s.size()-22;;--e) {
        if (s.substr(e,4)==std::string_view("PK\x05\x06",4) &&
            e+22+u16(s,e+20)==s.size()) {
            const auto count=u16(s,e+10);
            const std::size_t off=u32(s,e+16), len=u32(s,e+12);
            if (u16(s,e+4)||u16(s,e+6)||!count||count==65535||u16(s,e+8)!=count||
                off>e||len!=e-off) return false;
            std::size_t p=off;
            bool payload_present=false;
            for (unsigned i=0;i<count;++i) {
                if (p>e||e-p<46||s.substr(p,4)!=std::string_view("PK\x01\x02",4)) return false;
                const std::size_t n=u16(s,p+28),x=u16(s,p+30),c=u16(s,p+32);
                if (!n||46+n+x+c>e-p||u16(s,p+34)!=0) return false;
                const std::size_t local=u32(s,p+42),compressed=u32(s,p+20);
                if (local>=off||off-local<30||s.substr(local,4)!=std::string_view("PK\x03\x04",4)) return false;
                const std::size_t h=30+u16(s,local+26)+u16(s,local+28);
                if (h>off-local||compressed>off-local-h) return false;
                if (u16(s,local+26)!=n || s.substr(local+30,n)!=s.substr(p+46,n)) return false;
                if (u32(s,p+24)>0 && s[p+46+n-1]!='/') payload_present=true;
                p+=46+n+x+c;
            }
            return p==e && payload_present;
        }
        if (e==min) break;
    }
    return false;
}
inline std::string safe_component(std::string_view s) {
    std::string out;
    for (char c:s) {
        if (out.size()>=48) break;
        out+=((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_')?c:'_';
    }
    return out.empty()?"save":out;
}
inline bool real_directory(const std::string& p) {
    struct stat st{};
    return lstat(p.c_str(),&st)==0 && S_ISDIR(st.st_mode);
}
inline bool ensure_dir(const std::string& p) {
    if (mkdir(p.c_str(),0700)==0) return true;
    return errno==EEXIST && real_directory(p);
}
inline bool write_all(int fd,std::string_view data) {
    std::size_t off=0;
    while (off<data.size()) {
        auto n=write(fd,data.data()+off,data.size()-off);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) return false;
        off+=static_cast<std::size_t>(n);
    }
    return true;
}
inline bool readback(const std::string& path,std::string_view data) {
    const int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW);
    if(fd<0) return false;
    char buf[16384];
    std::size_t pos=0;
    bool ok=true;
    for(;;) {
        auto n=read(fd,buf,sizeof(buf));
        if(n<0&&errno==EINTR) continue;
        if(n<0){ok=false;break;}
        if(!n) break;
        const auto count=static_cast<std::size_t>(n);
        if(count>data.size()-pos||data.substr(pos,count)!=std::string_view(buf,count)){ok=false;break;}
        pos+=count;
    }
    if(close(fd)!=0) ok=false;
    return ok&&pos==data.size();
}
struct Archive { bool ok=false; std::string path; std::string error; };
inline Archive store_archive(const std::string& root,const Save& save,std::string_view bytes) {
    if (!zip_structure(bytes)) return {false,{},"Copia ZIP incompleta o no valida"};
    if (!ensure_dir(root)) return {false,{},"No se puede abrir el destino de copia"};
    const auto prefix=root+"/"+safe_component(save.title_id)+"_"+safe_component(save.save_name)
        +"_"+safe_component(save.uid)+"_"+std::to_string(static_cast<long long>(std::time(nullptr)));
    std::string dir;
    for(int i=0;i<1000;++i){
        auto candidate=prefix+"_"+std::to_string(i);
        if(mkdir(candidate.c_str(),0700)==0){dir=std::move(candidate);break;}
        if(errno!=EEXIST) return {false,{},"No se puede crear una copia nueva"};
    }
    if(dir.empty()) return {false,{},"No hay nombre libre para la copia"};
    const auto tmp=dir+"/save.zip.part", final=dir+"/save.zip";
    const auto fail=[&](const char* msg){
        unlink(tmp.c_str()); rmdir(dir.c_str()); return Archive{false,{},msg};
    };
    int fd=open(tmp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if(fd<0) return fail("No se puede abrir el fichero de copia");
    bool ok=write_all(fd,bytes);
    if(ok) ok=fsync(fd)==0;
    if(close(fd)!=0) ok=false;
    if(!ok||!readback(tmp,bytes)) return fail("No se pudo escribir y verificar la copia");
    if(rename(tmp.c_str(),final.c_str())!=0) return fail("No se pudo finalizar la copia");
    if(!readback(final,bytes)) return {false,final,"No se pudo verificar el archivo final; no restaurar"};
    return {true,final,{}};
}
} // namespace garlic::hkl
