// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>
#include <chrono>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <unistd.h>

namespace garlic::hkl {
constexpr unsigned lan_port=49182;
constexpr std::string_view lan_prefix="HKSV-DISCOVERY/1 ";
inline bool lan_private_ipv4(std::uint32_t host) {
    return (host>>24)==10 || (host>>20)==0xac1 || (host>>16)==0xc0a8 ||
           (host>>16)==0xa9fe;
}
inline bool lan_id(std::string_view id) {
    return id.size()==16&&std::all_of(id.begin(),id.end(),[](char c){return(c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
inline bool lan_packet(std::string_view packet,std::string_view own) {
    if(!packet.starts_with(lan_prefix))return false;
    const auto id=packet.substr(lan_prefix.size());
    return lan_id(id)&&id!=own;
}
struct LanPeer {std::string ip;std::string id;double seen=0;};
// Discovery only. No account IDs, file paths, saves or transfer endpoints.
class LanDiscovery {
    int fd_=-1;
    double now_=0,next_=0;
    std::string id_;
    std::vector<LanPeer> peers_;
public:
    LanDiscovery()=default;
    LanDiscovery(const LanDiscovery&)=delete;
    LanDiscovery& operator=(const LanDiscovery&)=delete;
    ~LanDiscovery(){stop();}
    bool active()const{return fd_>=0;}
    const std::vector<LanPeer>& peers()const{return peers_;}
    void stop(){
        if(fd_>=0)close(fd_);
        fd_=-1;peers_.clear();now_=next_=0;id_.clear();
    }
    bool start(){
        if(active())return true;
        fd_=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(fd_<0)return false;
        int yes=1,ttl=1;
        const int flags=fcntl(fd_,F_GETFL,0);
        if(flags<0||fcntl(fd_,F_SETFL,flags|O_NONBLOCK)<0 ||
           setsockopt(fd_,SOL_SOCKET,SO_BROADCAST,&yes,sizeof(yes))<0 ||
           setsockopt(fd_,IPPROTO_IP,IP_TTL,&ttl,sizeof(ttl))<0){stop();return false;}
        sockaddr_in addr{};
        addr.sin_family=AF_INET;addr.sin_port=htons(lan_port);addr.sin_addr.s_addr=htonl(INADDR_ANY);
        if(bind(fd_,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))<0){stop();return false;}
        // Ephemeral identifier, only for discarding our own broadcasts; NOT authentication.
        const auto ticks=static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        const auto wall=static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
        char id[17]{};
        std::snprintf(id,sizeof(id),"%016llx",static_cast<unsigned long long>(ticks^wall^reinterpret_cast<std::uintptr_t>(this)));
        id_=id;return true;
    }
    void tick(float dt){
        if(!active())return;
        now_+=std::clamp(static_cast<double>(dt),0.0,1.0);
        if(now_>=next_){
            next_=now_+2.0;
            const auto packet=std::string(lan_prefix)+id_;
            sockaddr_in dest{};
            dest.sin_family=AF_INET;dest.sin_port=htons(lan_port);dest.sin_addr.s_addr=htonl(INADDR_BROADCAST);
            (void)sendto(fd_,packet.data(),packet.size(),0,reinterpret_cast<sockaddr*>(&dest),sizeof(dest));
        }
        // Fixed work budget per UI frame. Never block waiting for a peer.
        for(int i=0;i<16;++i){
            char bytes[128];sockaddr_in from{};socklen_t n=sizeof(from);
            const auto got=recvfrom(fd_,bytes,sizeof(bytes),0,reinterpret_cast<sockaddr*>(&from),&n);
            if(got<0)break;
            if(from.sin_family!=AF_INET||ntohs(from.sin_port)!=lan_port||
                !lan_private_ipv4(ntohl(from.sin_addr.s_addr))||!lan_packet({bytes,static_cast<std::size_t>(got)},id_))continue;
            char ip[INET_ADDRSTRLEN]{};
            if(!inet_ntop(AF_INET,&from.sin_addr,ip,sizeof(ip)))continue;
            const auto peer_id=std::string(bytes+lan_prefix.size(),16);
            auto it=std::find_if(peers_.begin(),peers_.end(),[&](const LanPeer& p){return p.ip==ip;});
            if(it!=peers_.end()){it->id=peer_id;it->seen=now_;}
            else if(peers_.size()<16)peers_.push_back({ip,peer_id,now_});
        }
        std::erase_if(peers_,[&](const LanPeer& p){return now_-p.seen>8.0;});
    }
};
} // namespace garlic::hkl
