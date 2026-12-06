// SPDX-License-Identifier: GPL-3.0-or-later
#include "garlic/hkl_saves.hpp"
#include "garlic/hkl_stream.hpp"
#include "garlic/hkl_lan.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace garlic;
static std::string fixture_zip(){
    // One stored file "save.bin" containing "abc"; standard ZIP headers.
    auto put16=[](std::string& x,unsigned n){x+=char(n);x+=char(n>>8);};
    auto put32=[&](std::string& x,unsigned n){put16(x,n);put16(x,n>>16);};
    std::string s="PK\x03\x04";put16(s,20);put16(s,0);put16(s,0);put16(s,0);put16(s,0);
    put32(s,0x352441c2);put32(s,3);put32(s,3);put16(s,8);put16(s,0);s+="save.bin";s+="abc";
    unsigned off=s.size();s+="PK\x01\x02";put16(s,20);put16(s,20);put16(s,0);put16(s,0);
    put16(s,0);put16(s,0);put32(s,0x352441c2);put32(s,3);put32(s,3);put16(s,8);
    put16(s,0);put16(s,0);put16(s,0);put16(s,0);put32(s,0);put32(s,0);s+="save.bin";
    unsigned len=s.size()-off;s+="PK\x05\x06";put16(s,0);put16(s,0);put16(s,1);put16(s,1);
    put32(s,len);put32(s,off);put16(s,0);return s;
}
int main(){
    using namespace garlic::hkl;
    assert(lan_private_ipv4(0xc0a80101)&&lan_private_ipv4(0x0a000001)&&lan_private_ipv4(0xac1f0001));
    assert(!lan_private_ipv4(0x08080808)&&!lan_private_ipv4(0x7f000001)&&!lan_private_ipv4(0xac200001));
    assert(lan_packet("HKSV-DISCOVERY/1 0123456789abcdef","ffffffffffffffff"));
    assert(!lan_packet("HKSV-DISCOVERY/1 0123456789abcdef","0123456789abcdef"));
    assert(!lan_packet("HKSV-DISCOVERY/2 0123456789abcdef",""));
    assert(!lan_packet("HKSV-DISCOVERY/1 0123456789abcdef extra",""));
    assert(!lan_packet("HKSV-DISCOVERY/1 0123456789abcdeg",""));
    assert(selected_user({{"10000000","A"},{"20000000","B"}},"10000000")=="10000000");
    assert(selected_user({{"10000000","A"},{"20000000","B"}},"").empty());
    assert(selected_user({{"20000000","B"}},"")=="20000000");
    assert(selected_user({{"10000000","A"},{"10000000","Duplicate"}},"10000000").empty());
    const Save usb{7,"PPSA12345","slot","/usb/test","slot","Game","ps5",false,true,""};
    const Save ours{9,"PPSA12345","sdimg_slot","/test/ours","slot","Game","ps5",false,false,"10000000"};
    const Save other{10,"PPSA12345","slot","/test/other","slot","Game","ps5",false,false,"20000000"};
    std::vector<Save> saves{usb,ours,other};
    auto s=source(saves,usb.path,usb.title_id,usb.save_name,usb.type,true);
    assert(s && s->index==7);
    auto t=targets(saves,*s,"10000000");assert(t.size()==1&&t[0]->index==9);
    assert(targets(saves,*s,"30000000").empty());
    assert(!source(saves,"/stale",usb.title_id,usb.save_name,usb.type,true));
    auto duplicate=saves;duplicate.push_back(usb);
    assert(!source(duplicate,usb.path,usb.title_id,usb.save_name,usb.type,true));
    duplicate=saves;duplicate.push_back(ours);
    assert(targets(duplicate,usb,"10000000").size()==2);
    // Portable transfers: distinguish drive, game, save type and ambiguous copies.
    Save portable=usb; portable.path="/mnt/usb1/PS5/SAVEDATA/GARLIC/PPSA12345/slot";
    assert(portable_matches({portable},ours,1)==1);
    assert(portable_matches({portable},ours,0)==0);
    assert(portable_matches({portable},ours,-1)==0);
    auto wrong=portable;wrong.title_id="PPSA99999";
    assert(portable_matches({wrong},ours,1)==0);
    wrong=portable;wrong.type="ps4";assert(portable_matches({wrong},ours,1)==0);
    wrong=portable;wrong.save_name="other";assert(portable_matches({wrong},ours,1)==0);
    wrong=portable;wrong.path="/mnt/usb10/PS5/SAVEDATA/GARLIC";assert(portable_matches({wrong},ours,1)==0);
    wrong=portable;wrong.path="";assert(portable_matches({wrong},ours,1)==0);
    assert(portable_matches({portable,portable},ours,1)==2);
    Save normal=ours; normal.save_name="sdimg_sce_sdmemory";
    Save backup=normal; backup.save_name="sdimg_sce_bu_sce_sdmemory"; backup.backup=true;
    assert(!system_backup(normal)&&system_backup(backup));
    assert(save_label(normal)=="Memoria del juego");
    assert(save_label(backup)=="Respaldo: Memoria del juego");
    assert(!visible_save(backup,false,true)&&visible_save(backup,true,true));
    assert(visible_save(backup,false,false));
    backup.usb=true;assert(visible_save(backup,false,true));
    backup.usb=false;backup.backup=false;assert(system_backup(backup));
    normal.save_name="sdimg_SAVEDATASARC0002";
    assert(save_label(normal)=="Archivo de guardado 0002");
    normal.save_name="sdimg_unknown";assert(save_label(normal)=="unknown");
    Save local_save=ours;local_save.path="/local/normal";
    Save system=local_save;system.path="/local/backup";system.save_name="sdimg_sce_bu_slot";system.backup=true;
    const auto batch=title_batch({local_save,system,other,usb},local_save.title_id,local_save.uid);
    assert(batch.size()==2&&batch.front().path==local_save.path&&batch.back().path==system.path);
    assert(title_batch({local_save,local_save},local_save.title_id,local_save.uid).empty());
    assert(title_batch({local_save,system},local_save.title_id,"").empty());
    assert(original_present({local_save,usb},local_save)&&!original_present({usb},local_save));
    assert(location_label(local_save)=="Memoria interna (original)");
    assert(location_label(portable)=="USB 1 (copia)");
    assert(pfs_failure_note("Format PFS failed: 0xffffffe7",false).find("No existia")!=std::string::npos);
    assert(pfs_failure_note("sdimg_slot: Format PFS failed: 0xffffffe7",true).find("Ya existia")!=std::string::npos);
    assert(pfs_failure_note("Format PFS failed: 0xffffff00",false).empty());
    auto zip=fixture_zip();assert(zip_structure(zip));
    assert(!zip_structure(zip.substr(0,zip.size()-1)));
    assert(!zip_structure("{\"error\":\"failure\"}"));
    auto broken=zip;broken[0]='X';assert(!zip_structure(broken));
    char temp[]="/tmp/hkl-save-test-XXXXXX";assert(mkdtemp(temp));
    const auto root=std::string(temp)+"/backups";
    auto a=store_archive(root,ours,zip),b=store_archive(root,ours,zip);
    assert(a.ok&&b.ok&&a.path!=b.path&&readback(a.path,zip)&&readback(b.path,zip));
    assert(!store_archive(root,ours,"invalid").ok);
    assert(!store_archive(root+"/missing/child",ours,zip).ok);
    std::filesystem::create_directory_symlink(root,std::string(temp)+"/link");
    assert(!store_archive(std::string(temp)+"/link",ours,zip).ok);
    auto stream = [&](std::string body, std::size_t claimed, const std::string& type="application/zip"){
        const auto wire=std::string("HTTP/1.0 200 OK\r\nContent-Type: ")+type+"\r\nContent-Length: "+std::to_string(claimed)+"\r\n\r\n"+body;
        return store_stream_archive(root,ours,[&](const Writer& write,std::string& error){
            std::size_t pos=0;
            return receive_zip([&](char* p,std::size_t count)->ssize_t{
                auto n=std::min({count,wire.size()-pos,std::size_t(7)});
                std::copy_n(wire.data()+pos,n,p);pos+=n;return static_cast<ssize_t>(n);
            },write,error);
        });
    };
    auto streamed=stream(zip,zip.size());assert(streamed.ok&&readback(streamed.path,zip));
    assert(!stream(zip,zip.size()+1).ok);
    assert(!stream(zip,zip.size()-1).ok);
    assert(!stream(zip,zip.size(),"application/json").ok);
    auto damaged=zip;damaged[38]='z';assert(!stream(damaged,damaged.size()).ok);
    assert(!store_stream_archive(root,ours,[](const Writer& write,std::string& error){
        assert(write("partial"));error="simulated disconnect";return false;
    }).ok);
    // A transfer larger than the previous 64 MiB limit, split across small chunks.
    constexpr std::size_t big=65u<<20;
    std::size_t remaining=big;
    std::uint64_t total=0;
    const std::string hdr="HTTP/1.0 200 OK\r\nContent-Type: application/zip\r\nContent-Length: "+std::to_string(big)+"\r\n\r\n";
    bool sent=false;std::string err;
    assert(receive_zip([&](char* p,std::size_t n)->ssize_t{
        if(!sent){sent=true;assert(hdr.size()<=n);std::copy(hdr.begin(),hdr.end(),p);return hdr.size();}
        n=std::min(n,remaining);std::fill_n(p,n,'x');remaining-=n;return n;
    },[&](std::string_view b){total+=b.size();return true;},err)&&total==big);
    // Real stored ZIP over 64 MiB, built and written in small chunks.
    // The test itself does not allocate the entire archive in RAM.
    std::string block(16384,'x');
    std::uint32_t payload_crc=0xffffffffu;
    for(std::size_t n=0;n<big;n+=block.size())payload_crc=crc_update(payload_crc,block);
    payload_crc^=0xffffffffu;
    auto put16=[](std::string& x,unsigned n){x+=char(n);x+=char(n>>8);};
    auto put32=[&](std::string& x,unsigned n){put16(x,n);put16(x,n>>16);};
    std::string local="PK\x03\x04";put16(local,20);put16(local,0);put16(local,0);put16(local,0);put16(local,0);
    put32(local,payload_crc);put32(local,big);put32(local,big);put16(local,8);put16(local,0);local+="save.bin";
    const auto offset=static_cast<unsigned>(local.size()+big);
    std::string central="PK\x01\x02";put16(central,20);put16(central,20);put16(central,0);put16(central,0);
    put16(central,0);put16(central,0);put32(central,payload_crc);put32(central,big);put32(central,big);put16(central,8);
    put16(central,0);put16(central,0);put16(central,0);put16(central,0);put32(central,0);put32(central,0);central+="save.bin";
    const auto clen=static_cast<unsigned>(central.size());
    central+="PK\x05\x06";put16(central,0);put16(central,0);put16(central,1);put16(central,1);put32(central,clen);put32(central,offset);put16(central,0);
    std::vector<std::string> phases;
    std::uint64_t last_bytes=0;
    auto large=store_stream_archive(root,ours,[&](const Writer& write,std::string&){
        if(!write(local))return false;
        for(std::size_t n=0;n<big;n+=block.size())if(!write(block))return false;
        return write(central);
    },[&](const std::string& phase,std::uint64_t bytes){phases.push_back(phase);last_bytes=bytes;});
    assert(large.ok&&std::filesystem::file_size(large.path)==local.size()+big+central.size());
    assert(last_bytes==std::filesystem::file_size(large.path)&&phases.back()=="Copia comprobada");
    assert(file_error("write",ENOSPC).find("espacio insuficiente")!=std::string::npos);
    assert(file_error("write",EROFS).find("solo lectura")!=std::string::npos);
    assert(file_error("write",EIO).find("entrada/salida")!=std::string::npos);
    assert(file_error("write",EFBIG).find("demasiado grande")!=std::string::npos);
    // A failed producer must not leave a published archive or partial file.
    const auto before=std::distance(std::filesystem::directory_iterator(root),std::filesystem::directory_iterator{});
    assert(!store_stream_archive(root,ours,[](const Writer& write,std::string& error){
        assert(write("interrupted"));error="simulated I/O failure";return false;
    }).ok);
    assert(before==std::distance(std::filesystem::directory_iterator(root),std::filesystem::directory_iterator{}));
    for(const auto& entry:std::filesystem::recursive_directory_iterator(root))
        assert(entry.path().extension()!=".part");
    std::filesystem::remove_all(temp);
    std::cout<<"User selection, identity, ZIP structure, distinct backups, verification and failure cases passed\n";
}
