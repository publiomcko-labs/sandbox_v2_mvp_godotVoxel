#pragma once
#include "path.hpp"
#include <optional>
namespace sandbox::clean_hydraulics {
enum class ScoutSectionState { Certified, PendingUnknown, Unresolved };
struct ScoutSection { ScoutSectionState state=ScoutSectionState::Unresolved; int tiles=0; };
// Axis-aligned section through a tick-grid anchor. Each accepted tile is
// backed by a FREE voxel on both sides of the plane. Four-neighbor flood
// excludes disconnected pockets. Area is tiles/256 square metres.
// This is a local aperture, not a certificate of downstream channel capacity.
template<class Provider> ScoutSection scout_section(Provider&& get,const TickPoint& anchor,
    int axis,int radius,std::uint64_t rev){
    if(axis<0||axis>2||radius<0||radius>16)return {};
    constexpr auto min=std::int64_t(std::numeric_limits<std::int32_t>::min())*16+32;
    constexpr auto max=std::int64_t(std::numeric_limits<std::int32_t>::max())*16-32;
    for(auto p:anchor)if(p<min||p>max)return {};
    const int u=(axis+1)%3,v=(axis+2)%3,w=2*radius+1;
    std::vector<unsigned char> seen(static_cast<std::size_t>(w*w),0);
    std::vector<std::pair<int,int>> queue{{0,0}};
    seen[static_cast<std::size_t>(radius*w+radius)]=1;
    int count=0;
    for(std::size_t j=0;j<queue.size();++j){
        const auto [x,y]=queue[j];
        bool free=true;
        for(int side:{-1,0}){
            auto p=anchor;p[u]+=x;p[v]+=y;p[axis]+=side;
            CellKey k;k.level=4;
            for(int i=0;i<3;++i){
                const auto root=floor_root(p[i]);k.root[i]=static_cast<std::int32_t>(root);
                k.offset[i]=static_cast<int>(p[i]-root*16);
            }
            const auto s=classify(get(k.root),box_of(k),rev).state;
            if(s==Geometry::Unknown)return {ScoutSectionState::PendingUnknown,0};
            if(s!=Geometry::Free)free=false;
        }
        if(!free){if(j==0)return {};continue;}
        ++count;
        for(const auto& d:std::array<std::pair<int,int>,4>{{{1,0},{-1,0},{0,1},{0,-1}}}){
            const int a=x+d.first,b=y+d.second;
            if(a<-radius||a>radius||b<-radius||b>radius)continue;
            const auto idx=static_cast<std::size_t>((a+radius)*w+b+radius);
            if(!seen[idx]){seen[idx]=1;queue.emplace_back(a,b);}
        }
    }
    return {ScoutSectionState::Certified,count};
}
}
