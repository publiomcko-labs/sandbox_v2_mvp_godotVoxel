#pragma once
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <map>
namespace sandbox::clean_hydraulics {
// Single-threaded cooperative accounting. Reservations are estimates supplied
// by producers, not allocator instrumentation. Share one instance with DOM.
class ScoutBudget {
public:
    using Clock=std::chrono::steady_clock;
    struct Metrics { std::size_t bytes=0,peak_bytes=0,active=0,pending=0,operations=0; };
private:
    std::size_t bytes_limit_,active_limit_,pending_limit_,ops_limit_;
    Metrics m_{};
    std::map<std::uint64_t,std::pair<std::size_t,bool>> reservations_;
    std::map<std::uint64_t,std::size_t> storage_;
    Clock::time_point start_{};
    bool frame_=false;
public:
    explicit ScoutBudget(std::size_t bytes=128u*1024u*1024u,std::size_t active=16,
        std::size_t pending=256,std::size_t ops=4096):
        bytes_limit_(bytes),active_limit_(active),pending_limit_(pending),ops_limit_(ops){
        if(!bytes||bytes>128u*1024u*1024u||!active||active>16||!pending||pending>256||!ops||ops>4096)
            throw std::invalid_argument("shared budget limits");
    }
    ScoutBudget(const ScoutBudget&)=delete;
    ScoutBudget& operator=(const ScoutBudget&)=delete;
    bool reserve(std::uint64_t id,std::size_t bytes,bool active){
        if(!id||reservations_.count(id)||storage_.count(id))return false;
        auto& n=active?m_.active:m_.pending;
        if(!bytes||bytes>bytes_limit_-m_.bytes||n>=(active?active_limit_:pending_limit_))return false;
        reservations_.emplace(id,std::make_pair(bytes,active));
        ++n;m_.bytes+=bytes;m_.peak_bytes=std::max(m_.peak_bytes,m_.bytes);return true;
    }
    bool reserve_storage(std::uint64_t id,std::size_t bytes){
        if(!id||!bytes||reservations_.count(id)||storage_.count(id)||bytes>bytes_limit_-m_.bytes)return false;
        storage_.emplace(id,bytes);m_.bytes+=bytes;m_.peak_bytes=std::max(m_.peak_bytes,m_.bytes);return true;
    }
    bool release_storage(std::uint64_t id){
        const auto it=storage_.find(id);
        if(it==storage_.end())return false;
        m_.bytes-=it->second;storage_.erase(it);return true;
    }
    bool release(std::uint64_t id){
        const auto it=reservations_.find(id);
        if(it==reservations_.end())return false;
        const auto [bytes,active]=it->second;
        auto& n=active?m_.active:m_.pending;
        if(!n||!bytes||bytes>m_.bytes)return false;
        --n;m_.bytes-=bytes;reservations_.erase(it);return true;
    }
    void begin_frame(Clock::time_point now){start_=now;m_.operations=0;frame_=true;}
    bool consume(std::size_t ops,Clock::time_point now){
        if(!frame_||!ops||ops>ops_limit_-m_.operations||now<start_||
            now-start_>=std::chrono::milliseconds(2))return false;
        m_.operations+=ops;return true;
    }
    const Metrics& metrics()const{return m_;}
};
}
