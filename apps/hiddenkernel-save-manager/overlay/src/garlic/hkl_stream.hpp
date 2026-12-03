// HiddenKernel Save Manager — bounded-memory ZIP backup receiver.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "garlic/hkl_saves.hpp"
#include <array>
#include <charconv>
#include <functional>
#include <limits>
#include <cstdio>
#include <cstring>
#include <cctype>
#if defined(__linux__)
#include <sys/statvfs.h>
#endif

namespace garlic::hkl {
using Reader=std::function<ssize_t(char*,std::size_t)>;
using Writer=std::function<bool(std::string_view)>;
inline std::string lowercase(std::string_view s){
    std::string out(s);
    for(char& c:out)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
inline std::string_view trim(std::string_view s){
    while(!s.empty()&&(s.front()==' '||s.front()=='\t'))s.remove_prefix(1);
    while(!s.empty()&&(s.back()==' '||s.back()=='\t'))s.remove_suffix(1);
    return s;
}
inline bool receive_zip(const Reader& read,const Writer& write,std::string& error){
    std::array<char,16384> buf{};
    std::string header;
    std::uint64_t expected=0, received=0;
    bool headers=false, has_length=false, zip=false;
    for(;;){
        auto n=read(buf.data(),buf.size());
        if(n<0){error="Conexion interrumpida durante la copia";return false;}
        if(!n)break;
        if(static_cast<std::size_t>(n)>buf.size()){error="Respuesta invalida";return false;}
        std::string_view body(buf.data(),static_cast<std::size_t>(n));
        std::string first;
        if(!headers){
            header.append(body);
            auto end=header.find("\r\n\r\n");
            if(end==std::string::npos){
                if(header.size()>16384){error="Cabecera HTTP demasiado grande";return false;}
                continue;
            }
            if(end>16384){error="Cabecera HTTP demasiado grande";return false;}
            const auto line=header.find("\r\n");
            int status=0;
            if(line==std::string::npos||!header.starts_with("HTTP/")||
                std::sscanf(header.c_str(),"HTTP/%*s %d",&status)!=1||status!=200){
                error="Garlic no devolvio una copia HTTP valida";return false;
            }
            for(std::size_t p=line+2;p<end;){
                auto next=header.find("\r\n",p);
                if(next==std::string::npos||next>end){error="Cabecera incompleta";return false;}
                std::string_view field(header.data()+p,next-p);
                auto colon=field.find(':');
                if(colon==std::string_view::npos){error="Cabecera invalida";return false;}
                const auto key=lowercase(field.substr(0,colon));
                const auto val=trim(field.substr(colon+1));
                if(key=="content-length"){
                    std::uint64_t size=0;
                    auto parsed=std::from_chars(val.data(),val.data()+val.size(),size);
                    if(has_length||val.empty()||parsed.ec!=std::errc{}||parsed.ptr!=val.data()+val.size()){
                        error="Longitud de copia invalida";return false;
                    }
                    has_length=true;expected=size;
                }else if(key=="content-type"){
                    zip=lowercase(val).starts_with("application/zip");
                }else if(key=="transfer-encoding" && lowercase(val)!="identity"){
                    error="Formato de transferencia no admitido";return false;
                }else if(key=="content-encoding" && lowercase(val)!="identity"){
                    error="Codificacion no admitida";return false;
                }
                p=next+2;
            }
            if(!zip||!has_length||expected<22){error="Garlic no devolvio un ZIP con longitud verificable";return false;}
            first=header.substr(end+4);
            body=first;
            header.clear();headers=true;
        }
        if(body.size()>expected-received){error="Longitud de copia incorrecta";return false;}
        if(!body.empty()&&!write(body)){error="No se pudo escribir la copia (espacio o dispositivo)";return false;}
        received+=body.size();
    }
    if(!headers||received!=expected){error="Copia incompleta";return false;}
    return true;
}
inline std::uint32_t crc_update(std::uint32_t crc,std::string_view bytes){
    static const auto table=[]{
        std::array<std::uint32_t,256> t{};
        for(unsigned i=0;i<256;++i){auto c=std::uint32_t(i);for(int j=0;j<8;++j)c=(c>>1)^((c&1)?0xedb88320u:0u);t[i]=c;}
        return t;
    }();
    for(unsigned char c:bytes)crc=(crc>>8)^table[(crc^c)&255];
    return crc;
}
inline bool at(int fd,std::uint64_t offset,char* data,std::size_t count){
    if(offset>static_cast<std::uint64_t>(std::numeric_limits<off_t>::max())||
       lseek(fd,static_cast<off_t>(offset),SEEK_SET)<0)return false;
    while(count){
        auto n=read(fd,data,count);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)return false;
        data+=n;count-=static_cast<std::size_t>(n);
    }
    return true;
}
// Garlic writes classic ZIP with stored entries. Verify every stored entry's CRC,
// plus the complete archive checksum against the incoming stream. No extraction.
inline bool verify_zip_file(const std::string& path,std::uint64_t size,std::uint32_t expected_crc){
    if(size<22||size>static_cast<std::uint64_t>(std::numeric_limits<off_t>::max()))return false;
    int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW);
    if(fd<0)return false;
    struct Close{int fd;~Close(){close(fd);}} guard{fd};
    struct stat st{};
    if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<0||static_cast<std::uint64_t>(st.st_size)!=size)return false;
    const auto tail_size=static_cast<std::size_t>(std::min<std::uint64_t>(size,65557));
    std::string tail(tail_size,'\0');
    if(!at(fd,size-tail_size,tail.data(),tail.size()))return false;
    std::size_t e=tail.size()-22;
    for(;;){
        if(tail.compare(e,4,"PK\x05\x06",4)==0&&e+22+u16(tail,e+20)==tail.size())break;
        if(e==0)return false;
        --e;
    }
    const auto count=u16(tail,e+10);
    const std::uint64_t end=size-tail.size()+e, start=u32(tail,e+16), len=u32(tail,e+12);
    if(!count||count==65535||u16(tail,e+4)||u16(tail,e+6)||u16(tail,e+8)!=count||start>end||len!=end-start)return false;
    std::array<char,16384> buffer{};
    std::uint64_t p=start;
    bool has_payload=false;
    for(unsigned i=0;i<count;++i){
        std::string cd(46,'\0'),lh(30,'\0');
        if(p>end||end-p<46||!at(fd,p,cd.data(),cd.size())||cd.compare(0,4,"PK\x01\x02",4)!=0)return false;
        const std::uint64_t n=u16(cd,28),extra=u16(cd,30),comment=u16(cd,32),local=u32(cd,42),bytes=u32(cd,20);
        if(!n||46+n+extra+comment>end-p||u16(cd,34)||u16(cd,10)!=0||bytes!=u32(cd,24)||
           local>=start||start-local<30||!at(fd,local,lh.data(),lh.size())||
           lh.compare(0,4,"PK\x03\x04",4)!=0||u16(lh,8)!=0||u16(lh,26)!=n)return false;
        const std::uint64_t data=local+30+n+u16(lh,28);
        if(data>start||bytes>start-data)return false;
        std::string name(static_cast<std::size_t>(n),'\0'),local_name(name.size(),'\0');
        if(!at(fd,p+46,name.data(),name.size())||!at(fd,local+30,local_name.data(),local_name.size())||name!=local_name)return false;
        std::uint32_t crc=0xffffffffu;
        for(std::uint64_t j=0;j<bytes;){
            auto chunk=static_cast<std::size_t>(std::min<std::uint64_t>(buffer.size(),bytes-j));
            if(!at(fd,data+j,buffer.data(),chunk))return false;
            crc=crc_update(crc,{buffer.data(),chunk});j+=chunk;
        }
        if((crc^0xffffffffu)!=u32(cd,16))return false;
        if(bytes&&name.back()!='/')has_payload=true;
        p+=46+n+extra+comment;
    }
    if(p!=end||!has_payload)return false;
    std::uint32_t crc=0xffffffffu;
    for(std::uint64_t i=0;i<size;){
        auto chunk=static_cast<std::size_t>(std::min<std::uint64_t>(buffer.size(),size-i));
        if(!at(fd,i,buffer.data(),chunk))return false;
        crc=crc_update(crc,{buffer.data(),chunk});i+=chunk;
    }
    return (crc^0xffffffffu)==expected_crc;
}
using Producer=std::function<bool(const Writer&,std::string&)>;
using Progress=std::function<void(const std::string&,std::uint64_t)>;
inline std::string file_error(const std::string& operation,int code){
    if(code==ENOSPC) return operation+": espacio insuficiente (ENOSPC)";
#ifdef EDQUOT
    if(code==EDQUOT) return operation+": cuota de disco agotada";
#endif
    if(code==EROFS) return operation+": unidad de solo lectura";
    if(code==EACCES||code==EPERM) return operation+": permiso denegado";
    if(code==EIO) return operation+": error de entrada/salida; comprueba el dispositivo";
    if(code==ENODEV||code==ENOENT) return operation+": destino ausente o desconectado";
    if(code==EFBIG) return operation+": archivo demasiado grande para el sistema de archivos";
    return operation+" (errno "+std::to_string(code)+": "+std::strerror(code)+")";
}
inline Archive store_stream_archive(const std::string& root,const Save& save,const Producer& produce,const Progress& progress={}){
    const auto report=[&](const std::string& phase,std::uint64_t bytes){if(progress)progress(phase,bytes);};
    report("Preparando destino",0);
    if(!ensure_dir(root))return {false,{},file_error("No se puede abrir el destino",errno)};
    const auto prefix=root+"/"+safe_component(save.title_id)+"_"+safe_component(save.save_name)
        +"_"+safe_component(save.uid)+"_"+std::to_string(static_cast<long long>(std::time(nullptr)));
    std::string dir;
    for(int i=0;i<1000;++i){
        auto candidate=prefix+"_"+std::to_string(i);
        if(mkdir(candidate.c_str(),0700)==0){dir=std::move(candidate);break;}
        if(errno!=EEXIST)return {false,{},file_error("No se puede crear una copia nueva",errno)};
    }
    if(dir.empty())return {false,{},"No hay nombre libre para la copia"};
    const auto tmp=dir+"/save.zip.part",final=dir+"/save.zip";
    const auto fail=[&](std::string message){unlink(tmp.c_str());rmdir(dir.c_str());return Archive{false,{},std::move(message)};};
    int fd=open(tmp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if(fd<0)return fail(file_error("No se puede abrir el fichero de copia",errno));
    std::uint64_t size=0;std::uint32_t crc=0xffffffffu;
    std::string error,write_error;
    std::uint64_t next_report=0;
    report("Esperando que Garlic prepare el ZIP",0);
    bool ok=produce([&](std::string_view chunk){
        if(chunk.size()>std::numeric_limits<std::uint64_t>::max()-size){
            write_error="Longitud de copia fuera de rango";return false;
        }
#if defined(__linux__)
        // Keep a small reserve on hosts where the filesystem query is available.
        struct statvfs space{};
        if(fstatvfs(fd,&space)!=0||!space.f_frsize){write_error="No se pudo consultar el espacio disponible";return false;}
        if(space.f_bavail < (chunk.size()+space.f_frsize-1)/space.f_frsize + ((16u<<20)+space.f_frsize-1)/space.f_frsize){
            write_error="Espacio insuficiente: se conserva una reserva de 16 MiB";return false;
        }
#endif
        if(!write_all(fd,chunk)){write_error=file_error("No se pudo escribir la copia",errno);return false;}
        size+=chunk.size();crc=crc_update(crc,chunk);
        if(size>=next_report){report("Recibiendo y guardando ZIP",size);next_report=size+(1u<<20);}
        return true;
    },error);
    if(!write_error.empty()){ok=false;error=write_error;}
    if(ok){report("Sincronizando datos con el almacenamiento",size);if(fsync(fd)!=0){error=file_error("No se pudo sincronizar la copia",errno);ok=false;}}
    if(close(fd)!=0&&ok){ok=false;error=file_error("No se pudo cerrar el archivo",errno);}
    if(!ok)return fail(error.empty()?"No se pudo escribir o sincronizar la copia":error);
    report("Comprobando estructura y CRC del ZIP",size);
    if(!verify_zip_file(tmp,size,crc^0xffffffffu))return fail("ZIP incompleto, danado o de formato no admitido");
    report("Finalizando copia",size);
    if(rename(tmp.c_str(),final.c_str())!=0)return fail(file_error("No se pudo finalizar la copia",errno));
    report("Verificando copia final",size);
    if(!verify_zip_file(final,size,crc^0xffffffffu))return {false,final,"El archivo final no supera la verificacion; no utilizar"};
    report("Copia comprobada",size);
    return {true,final,{}};
}
} // namespace garlic::hkl
