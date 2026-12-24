#pragma once
#include "field_adapter.hpp"
#include "preview_capacity.hpp"
#include <chrono>
#include <queue>
#include <string_view>

namespace sandbox::clean_hydraulics {
// Experimental surface-only producer. One 12.5 cm XZ column per footprint,
// with a conservative floor from its four trilinear corner columns. It is
// not a general 3D flood: multivalued vertical geometry is rejected.
class SurfaceBasin {
    static constexpr int step_ticks=2, unseen=INT32_MIN, blocked=INT32_MAX;
    static constexpr std::size_t max_columns=1048576;
    using Item=std::pair<int,int>;
    struct Column { int floor=unseen; bool queued=false,settled=false; };
    DependencyRoot origin_,size_;
    std::vector<std::uint8_t> bytes_;
    std::uint64_t revision_;
    int ceiling_,nx_,nz_,level_=0;
    int edge_axis_=-1,edge_direction_=0;
    std::vector<Column> columns_;
    std::vector<int> vertices_;
    std::vector<FieldCell> roots_;
    std::vector<bool> read_;
    std::priority_queue<Item,std::vector<Item>,std::greater<Item>> frontier_;
    const char* status_="PENDING";
    std::size_t tested_=0,admitted_=0,reads_=0,vertices_tested_=0;
    int vertex(int x,int z) {
        auto& cached=vertices_[std::size_t(x)*(nz_+1)+z];
        if(cached!=unseen)return cached;
        ++vertices_tested_;
        const int rx=std::min(x/8,int(size_[0])-2),rz=std::min(z/8,int(size_[2])-2);
        const double fx=(x-rx*8)/8.0,fz=(z-rz*8)/8.0;
        const Sdf16Capture capture{origin_,size_,revision_,true,bytes_};
        // Cache native-root SDF corner reads across all horizontal columns.
        auto values=[&](int y){
            const auto i=std::size_t((rx*(size_[2]-1)+rz)*(size_[1]-1)+y);
            if(!read_[i]){
                roots_[i]=capture.read({origin_[0]+rx,origin_[1]+y,origin_[2]+rz},revision_);
                read_[i]=true;++reads_;
            }
            const auto& c=roots_[i].corners;
            auto at=[&](int side){
                return (1-fz)*((1-fx)*c[side]+fx*c[2+side])+fz*((1-fx)*c[4+side]+fx*c[6+side]);
            };
            return std::pair{at(0),at(1)};
        };
        constexpr double margin=0.0001;
        double floor=0;
        bool free=false,complex=false;
        for(int y=0;y<size_[1]-1;++y){
            const int bottom=(origin_[1]+y)*16;
            if(bottom>=ceiling_)break;
            const auto [a,b]=values(y);
            const int top=std::min(bottom+16,ceiling_);
            const double end=a+(b-a)*(top-bottom)/16.0;
            if(y==0&&a>margin){free=true;complex=true;}
            if(a<=margin&&end>margin){
                floor=bottom+16.0*(margin-a)/(b-a);
                free=true;
            }
            if(a>margin&&end<=margin){free=false;complex=true;}
        }
        if(!free)return cached=blocked;
        if(complex){return cached=blocked-1;}
        // Round upward, never admitting an intersecting subcell.
        const auto tick=std::int64_t(std::ceil(floor/step_ticks))*step_ticks;
        return cached=tick>=ceiling_?blocked:int(tick);
    }
    int column_floor(int x,int z){
        const int i=x*nz_+z;
        auto& c=columns_[std::size_t(i)];
        if(c.floor!=unseen)return c.floor;
        ++tested_;
        const int a=vertex(x,z),b=vertex(x+1,z),d=vertex(x,z+1),e=vertex(x+1,z+1);
        if(a==blocked||b==blocked||d==blocked||e==blocked)return c.floor=blocked;
        if(a==blocked-1||b==blocked-1||d==blocked-1||e==blocked-1)return c.floor=blocked-1;
        return c.floor=std::max({a,b,d,e});
    }
    void enqueue(int x,int z,int activation){
        if(x<0||z<0||x>=nx_||z>=nz_){
            edge_axis_=(x<0||x>=nx_)?0:2;
            edge_direction_=(x<0||z<0)?-1:1;
            status_="SEARCH_LIMIT";return;
        }
        auto& c=columns_[std::size_t(x*nz_+z)];
        if(c.queued)return;
        const int f=column_floor(x,z);
        if(f==blocked)return;
        if(f==blocked-1){status_="UNSUPPORTED_VERTICAL_GEOMETRY";return;}
        c.queued=true;
        frontier_.emplace(std::max(f,activation),x*nz_+z);
    }
public:
    SurfaceBasin(const Sdf16Capture& capture,std::array<std::int64_t,3> seed,int ceiling):
        origin_(capture.origin),size_(capture.size),revision_(capture.revision),ceiling_(ceiling),nx_(0),nz_(0){
        std::int64_t samples=1;
        for(int i=0;i<3;++i){
            if(size_[i]<2||size_[i]>262144||samples>262144/size_[i]||origin_[i]<-134217727||std::int64_t(origin_[i])+size_[i]>134217727)
                throw std::invalid_argument("surface shape");
            samples*=size_[i];
        }
        if(!capture.available||capture.bytes.size()!=std::size_t(samples*2)||ceiling<=std::int64_t(origin_[1])*16||
           ceiling>std::int64_t(origin_[1]+size_[1]-1)*16||ceiling-std::int64_t(origin_[1])*16>=512)
            throw std::invalid_argument("surface bounds");
        nx_=(size_[0]-1)*8;nz_=(size_[2]-1)*8;
        if(std::size_t(nx_+1)*(nz_+1)>max_columns)throw std::invalid_argument("surface column limit");
        bytes_.assign(capture.bytes.begin(),capture.bytes.end());
        columns_.resize(std::size_t(nx_)*nz_);
        vertices_.assign(std::size_t(nx_+1)*(nz_+1),unseen);
        roots_.resize(std::size_t(size_[0]-1)*(size_[1]-1)*(size_[2]-1));read_.resize(roots_.size());
        const auto x=seed[0]-std::int64_t(origin_[0])*16,z=seed[2]-std::int64_t(origin_[2])*16;
        if(x<0||z<0||x>=nx_*2||z>=nz_*2)throw std::invalid_argument("surface seed");
        enqueue(int(x/2),int(z/2),unseen);
        if(frontier_.empty()&&std::string_view(status_)=="PENDING")status_="SEED_BLOCKED";
    }
    const char* status()const{return status_;}
    std::size_t admitted()const{return admitted_;}
    std::size_t tested()const{return tested_;}
    std::size_t reads()const{return reads_;}
    std::size_t vertices_tested()const{return vertices_tested_;}
    int level()const{return level_;}
    int edge_axis()const{return edge_axis_;}
    int edge_direction()const{return edge_direction_;}
    std::size_t advance(std::size_t budget,int us){
        const auto start=std::chrono::steady_clock::now();
        std::size_t ops=0;
        while(std::string_view(status_)=="PENDING"&&ops<budget){
            if(frontier_.empty()){status_="READY";break;}
            const auto [cost,i]=frontier_.top();frontier_.pop();
            columns_[std::size_t(i)].settled=true;
            level_=cost;++admitted_;++ops;
            const int x=i/nz_,z=i%nz_;
            enqueue(x-1,z,cost);if(std::string_view(status_)!="PENDING")break;
            enqueue(x+1,z,cost);if(std::string_view(status_)!="PENDING")break;
            enqueue(x,z-1,cost);if(std::string_view(status_)!="PENDING")break;
            enqueue(x,z+1,cost);
            if(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count()>=us)break;
        }
        return ops;
    }
    bool contains(std::array<std::int64_t,3> p)const{
        const auto x=p[0]-std::int64_t(origin_[0])*16,z=p[2]-std::int64_t(origin_[2])*16;
        if(x<0||z<0||x>=nx_*2||z>=nz_*2)return false;
        const auto& c=columns_[std::size_t(x/2)*nz_+std::size_t(z/2)];
        return c.settled&&p[1]>=c.floor&&p[1]<ceiling_;
    }
    // Exact row spans are the profile. Live rendering may request only the
    // current horizontal perimeter, so interior volumes are never drawn.
    std::vector<std::int32_t> runs(bool perimeter=false)const{
        std::vector<std::int32_t> out;
        auto settled=[&](int x,int z){return x>=0&&z>=0&&x<nx_&&z<nz_&&columns_[std::size_t(x*nz_+z)].settled;};
        for(int x=0;x<nx_;++x)for(int z=0;z<nz_;){
            auto include=[&](int zz){
                return settled(x,zz)&&(!perimeter||!settled(x-1,zz)||!settled(x+1,zz)||!settled(x,zz-1)||!settled(x,zz+1));
            };
            if(!include(z)){++z;continue;}
            const int f=columns_[std::size_t(x*nz_+z)].floor;
            const int begin=z++;
            while(z<nz_&&include(z)&&columns_[std::size_t(x*nz_+z)].floor==f)++z;
            const int top=perimeter&&std::string_view(status_)!="READY"?std::min(ceiling_,std::max(f+1,level_+2)):ceiling_;
            out.insert(out.end(),{origin_[0]*16+x*2,f,origin_[2]*16+begin*2,2,top-f,(z-begin)*2});
        }
        return out;
    }
    std::optional<PreviewCapacity> profile()const{
        if(std::string_view(status_)!="READY")return {};
        return preview_surface_capacity(runs(),ceiling_);
    }
};
}
