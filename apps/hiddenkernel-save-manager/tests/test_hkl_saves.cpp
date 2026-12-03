// SPDX-License-Identifier: GPL-3.0-or-later
#include "garlic/hkl_saves.hpp"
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
    std::filesystem::remove_all(temp);
    std::cout<<"User selection, identity, ZIP structure, distinct backups, verification and failure cases passed\n";
}
