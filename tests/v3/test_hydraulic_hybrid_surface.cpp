#include "core/hydraulic_hybrid_surface.hpp"
#include <cassert>
#include <iostream>
#include <thread>
using namespace sandbox::hydraulic;
int main(){
    tp::Snapshot s{{0,0,0},4,8,4,1,1,std::vector<std::uint8_t>(4*8*4,0)};
    // Ring with dry central island, separate covered lower interval
    // beneath the same XZ coordinates. No global height mask.
    for(int z=0;z<4;++z)for(int x=0;x<4;++x) {
        if(x==1&&z==1)continue;
        for(int y=4;y<8;++y)s.air[static_cast<std::size_t>((z*4+x)*8+y)]=1;
        for(int y=0;y<2;++y)s.air[static_cast<std::size_t>((z*4+x)*8+y)]=1;
    }
    Domain d({{"water",1,1000}},4,4,1,0);
    assert(d.publish(tp::extract(s)));
    assert(d.seed_finite("upper",{0.5,4.1,0.5},0,5,true));
    assert(d.seed_finite("lower",{0.5,0.1,0.5},0,1,true));
    auto inputs=hybrid::snapshot(d,8);assert(inputs.size()==1);
    const auto mass=d.graph().finite();
    auto batch=hybrid::build(inputs.begin()->second);
    const auto &v=batch.materials.at(0);assert(!v.empty());
    // B2 batches exactly the H14 support/attributes (excluding provably
    // invisible triangles). Synthetic solid island is depth-clipped by
    // terrain; physical occupation is still independently authoritative.
    assert(!d.wet_at({1.5,4.5,1.5}).has_value());
    std::vector<hybrid::Vertex> expected;
    const auto &in=inputs.begin()->second;
    for(const auto &c:in.geometry->compartments) {
        const auto w=std::find_if(in.wet.begin(),in.wet.end(),[&](const auto &item){return item.local==c.id;});
        if(w==in.wet.end())continue;
        const bool exposed=std::any_of(c.spans.begin(),c.spans.end(),[](const auto &span){return span.top==8;});
        for(const auto &patch:surface::build(*in.geometry,c,8))for(std::size_t i=0;i+2<patch.vertices.size();i+=3) {
            bool below=true,above=true;
            std::array<hybrid::Vertex,3> tri{};
            for(std::size_t j=0;j<3;++j) {
                const auto &p=patch.vertices[i+j];
                const double y=w->visual+p.offset,floor=p.floor-(exposed?1.35:0.35);
                tri[j]={p.x,y,p.z,floor,double(patch.ceiling)};
                below=below&&y<floor-0.0001;above=above&&y>double(patch.ceiling)+0.0001;
            }
            if(!below&&!above)expected.insert(expected.end(),tri.begin(),tri.end());
        }
    }
    assert(v.size()==expected.size());
    bool lower=false,upper=false;
    for(std::size_t i=0;i<v.size();++i) {
        const auto &a=v[i],&b=expected[i];
        assert(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.floor==b.floor&&a.ceiling==b.ceiling);
        lower=lower||a.y==1;upper=upper||a.y==5;
    }
    assert(lower&&upper);
    hybrid::CachedTile cache;
    auto first=hybrid::build(in,&cache);auto second=hybrid::build(in,&cache);
    assert(first.materials.at(0).size()==second.materials.at(0).size()&&cache.geometry==in.geometry);
    assert(d.graph().finite()==mass);
    // Read-only cache: no result may be returned for invalidated revision.
    hybrid::Renderer renderer;renderer.poll(inputs);
    d.invalidate(s.origin,2);auto invalid=hybrid::snapshot(d,8);assert(invalid.empty());
    for(int i=0;i<100;++i){assert(renderer.poll(invalid).empty());std::this_thread::yield();}
    assert(d.graph().finite()==mass);
    // I2: a variable head shared edge is identical even when built
    // independently on each tile. A second layer stays independent,
    // and a dry open column receives no rendered primary triangle.
    tp::Snapshot left{{0,0,0},2,8,2,1,1,std::vector<std::uint8_t>(2*8*2,1)};
    auto right=left;right.origin.x=2;
    hybrid::Input il{left.origin,std::make_shared<const tp::Result>(tp::extract(left)),{},8,{}};
    hybrid::Input ir{right.origin,std::make_shared<const tp::Result>(tp::extract(right)),{},8,{}};
    hybrid::Cell u{1,0,0,8000,0,2.0,{2,2,2,2}},w{2,0,0,8000,0,2.5,{2.5,2.5,2.5,2.5}};
    il.cells={u};il.neighbors={w};ir.cells={w};ir.neighbors={u};
    const auto al=hybrid::build(il),ar=hybrid::build(ir);
    std::set<std::pair<double,double>> le,re;
    for(const auto &p:al.materials.at(0)){assert(p.x>=1&&p.x<=2);if(p.x==2)le.insert({p.z,p.y});}
    for(const auto &p:ar.materials.at(0)){assert(p.x>=2&&p.x<=3);if(p.x==2)re.insert({p.z,p.y});}
    assert(le==re&&le.size()==2&&le.begin()->second==2.25);
    // Distinct covered layer, different free surface, no accidental join.
    il.cells.push_back({1,0,0,1000,0,0.5,{0.5,0.5,0.5,0.5}});
    const auto layers=hybrid::build(il);
    bool has_lower=false;
    for(const auto &p:layers.materials.at(0))if(p.ceiling==1){has_lower=true;assert(p.y==0.5);}
    assert(has_lower);
    // I7: a changed dry-bank input with no visible output must become
    // current without requesting another empty Godot mesh publication.
    hybrid::Input empty{left.origin,il.geometry,{},8,{}};
    empty.layered=true;
    hybrid::Renderer cached_renderer;
    std::map<sandbox::core::Region,hybrid::Input> desired{{empty.tile,empty}};
    auto await_current=[&](std::size_t expected_updates){
        std::size_t updates=0;
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
        while(!cached_renderer.current(desired.begin()->second)&&std::chrono::steady_clock::now()<deadline){
            updates+=cached_renderer.poll(desired).size();
            std::this_thread::yield();
        }
        assert(cached_renderer.current(desired.begin()->second));
        assert(updates==expected_updates);
    };
    await_current(1);
    desired.begin()->second.adjacent_geometry.insert(right.origin);
    await_current(0);
    desired.clear();cached_renderer.poll(desired);
    desired.emplace(empty.tile,empty);
    await_current(1);
    // I7b: only exposed border donors require a dry target. Dirty
    // groups include old ownership links and diagonal neighbors.
    assert(hybrid::bank_has_donor(il,right.origin));
    auto interior=il;
    interior.cells={{0,0,0,8000,0,2.0,{2,2,2,2}}};
    assert(!hybrid::bank_has_donor(interior,right.origin));
    interior.cells={{1,0,0,1000,0,0.5,{0.5,0.5,0.5,0.5}}};
    assert(!hybrid::bank_has_donor(interior,right.origin));
    auto a=il,b=ir,c=ir;
    c.tile.x=20;
    a.adjacent_geometry={};b.adjacent_geometry={};c.adjacent_geometry={};
    auto prev=a;prev.adjacent_geometry.insert(b.tile);
    const auto groups=hybrid::dirty_groups({a,b,c},{{a.tile,prev}});
    assert(groups.at(a.tile)==groups.at(b.tile)&&groups.at(a.tile)!=groups.at(c.tile));
    // I8: a solid bank beside two connected, unequal wet heads must
    // share exact edge elevations with both primary and adjacent bank
    // triangles, not a per-donor plane offset by 3mm.
    tp::Snapshot bank{{0,0,0},4,8,4,1,1,std::vector<std::uint8_t>(4*8*4,0)};
    for(int z=0;z<2;++z)for(int y=0;y<8;++y)bank.air[static_cast<std::size_t>(z*4*8+y)]=1;
    bank.surface_floor.assign(25,0.0f);
    hybrid::Input bi{bank.origin,std::make_shared<const tp::Result>(tp::extract(bank)),{},8,{}};
    bi.layered=true;
    bi.cells={{0,0,0,8000,0,2.0,{2,2,2,2}},{0,1,0,8000,0,2.5,{2.5,2.5,2.5,2.5}}};
    const auto bm=hybrid::build(bi);
    const auto &bv=bm.materials.at(0);
    assert(bv.size()>12);
    std::set<double> shared_heights,outer_heights;
    for(const auto &p:bv){
        if(p.x==1&&p.z==1)shared_heights.insert(p.y);
        if(p.x==2&&p.z==1)outer_heights.insert(p.y);
    }
    assert(shared_heights.size()==1&&*shared_heights.begin()==2.25);
    assert(outer_heights.size()==1&&*outer_heights.begin()==2.25);
    // I10b: a primary/bank change must invalidate its entire dependency
    // ring, including unchanged neighbors of a removed bank. Compare
    // incremental inputs to a fresh build after every mutation.
    using Region=sandbox::core::Region;
    std::map<Region,hybrid::Input> primary;
    std::map<Region,std::shared_ptr<const tp::Result>> known;
    for(int x=0;x<8;x+=2)for(int z=0;z<8;z+=2){
        auto tile_snapshot=left;tile_snapshot.origin={x,0,z};known[tile_snapshot.origin]=std::make_shared<const tp::Result>(tp::extract(tile_snapshot));
    }
    auto make_primary=[&](Region k,double head){
        hybrid::Input in{k,known.at(k),{},8,{}};in.layered=true;
        in.cells={{k.x+1,k.z+1,0,8000,0,head,{head,head,head,head}}};primary.insert_or_assign(k,std::move(in));
    };
    auto fetch_primary=[&](Region k)->std::optional<hybrid::Input>{
        auto it=primary.find(k);if(it==primary.end())return std::nullopt;return it->second;
    };
    auto fetch_geometry=[&](Region k)->std::shared_ptr<const tp::Result>{
        auto it=known.find(k);return it==known.end()?nullptr:it->second;
    };
    make_primary({0,0,0},2.0);make_primary({4,0,4},2.5);make_primary({6,0,6},2.1);
    hybrid::LayeredInputCache incremental;
    auto verify_cache=[&](std::set<Region> changes){
        const auto &actual=incremental.update(changes,2,8,fetch_primary,fetch_geometry);
        // Independent original full-map algorithm.
        auto expected=primary;
        std::set<Region> banks;
        for(const auto &[k,in]:primary)for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz){
            Region q{k.x+dx*2,k.y,k.z+dz*2};
            if(!primary.contains(q)&&known.contains(q)&&hybrid::bank_has_donor(in,q))banks.insert(q);
        }
        for(auto k:banks){hybrid::Input in{k,known.at(k),{},8,{}};in.layered=true;expected.emplace(k,std::move(in));}
        for(auto &[k,in]:expected)for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz){
            if(!dx&&!dz)continue;
            auto n=expected.find({k.x+dx*2,k.y,k.z+dz*2});if(n==expected.end())continue;
            in.adjacent_geometry.insert(n->first);
            for(const auto &cell:n->second.cells){
                const int pad=cell.ceiling_mm==(k.y+8)*1000?2:1;
                if(cell.x>=k.x-pad&&cell.x<k.x+2+pad&&cell.z>=k.z-pad&&cell.z<k.z+2+pad)in.neighbors.push_back(cell);
            }
        }
        assert(actual.size()==expected.size());
        for(const auto &[k,in]:expected)assert(actual.at(k).same(in));
    };
    std::set<Region> all;for(const auto &[k,g]:known){(void)g;all.insert(k);}
    verify_cache(all);
    const auto before=incremental.input_rebuilds();verify_cache({});assert(before==incremental.input_rebuilds());
    // Repeating an unchanged wet primary invalidation must not rebuild
    // any adjacent presentation input or change the visible result.
    verify_cache({{0,0,0}});
    assert(incremental.input_rebuilds()==before);
    make_primary({0,0,0},2.2);verify_cache({{0,0,0}});
    primary.erase({4,0,4});verify_cache({{4,0,4}});
    known.erase({2,0,2});verify_cache({{2,0,2}});
    auto replacement=left;replacement.origin={2,0,2};replacement.revision=2;
    known[replacement.origin]=std::make_shared<const tp::Result>(tp::extract(replacement));
    make_primary({2,0,2},1.8);verify_cache({{2,0,2}});
    // I11b: independently accepted adjacent exposed quads may have
    // different head elevations. Seal the actual common edge exactly
    // once without changing either footprint, slot, or roof layer.
    auto quad=[](double x,double y,double cap){
        const hybrid::Vertex p0{x,y,0,0,cap},p1{x+1,y,0,0,cap},p2{x+1,y,1,0,cap},p3{x,y,1,0,cap};
        return hybrid::MaterialVertices{{0,{p0,p1,p2,p0,p2,p3}}};
    };
    const auto west_patch=quad(1,1.86,8),east_patch=quad(2,1.93,8);
    auto stitched=west_patch;
    hybrid::stitch_tile_edge(stitched,west_patch,east_patch,true,2);
    assert(stitched.at(0).size()==12);
    for(std::size_t i=6;i<12;++i){
        const auto &p=stitched.at(0)[i];assert(p.x==2&&p.z>=0&&p.z<=1&&(p.y==1.86||p.y==1.93)&&p.ceiling==8);
    }
    auto no_join=west_patch;
    hybrid::stitch_tile_edge(no_join,west_patch,quad(2,1.93,3),true,2);
    assert(no_join==west_patch);
    hybrid::stitch_tile_edge(no_join,west_patch,quad(2,1.86,8),true,2);
    assert(no_join==west_patch);
    hybrid::stitch_tile_edge(no_join,west_patch,{},true,2);
    assert(no_join==west_patch);
    // I12: fractional shallow front, no triangle outside its original
    // wet cell, and arbitrary partial segments stitched only on overlap.
    auto front_snapshot=left;
    front_snapshot.render_pad=1;
    front_snapshot.render_sdf.assign(5*5*9,1024);
    front_snapshot.halo_air.assign(4*4*8,1);
    front_snapshot.halo_floor.assign(25,0.0f);
    hybrid::Input front{left.origin,std::make_shared<const tp::Result>(tp::extract(front_snapshot)),{},8,{}};
    front.layered=true;
    front.cells={{0,0,0,8000,0,0.005,{0.005,0.005,0.005,0.005}}};
    const auto clipped_front=hybrid::build(front);
    double area=0;
    const auto &fv=clipped_front.materials.at(0);
    for(std::size_t i=0;i<fv.size();i+=3){
        const auto &p=fv[i],&q=fv[i+1],&rr=fv[i+2];
        area+=std::abs((q.x-p.x)*(rr.z-p.z)-(q.z-p.z)*(rr.x-p.x))*0.5;
        for(const auto *vtx:{&p,&q,&rr})assert(vtx->x>=0&&vtx->x<=1&&vtx->z>=0&&vtx->z<=1);
    }
    assert(area>0&&area<1);
    hybrid::MaterialVertices partial{{0,{{2,1.93,0.25,0,8},{3,1.93,0.5,0,8},{2,1.93,0.75,0,8}}}};
    auto overlap=west_patch;
    hybrid::stitch_tile_edge(overlap,west_patch,partial,true,2);
    assert(overlap.at(0).size()==12);
    for(std::size_t i=6;i<12;++i)assert(overlap.at(0)[i].z>=0.25&&overlap.at(0)[i].z<=0.75);
    // Exposed deep front adjacent to certified open air has a rounded
    // subcell contour strictly inside its physically wet 1m footprint.
    // Solid banks and all fully wet interiors retain the fast path.
    auto deep_front=front;
    deep_front.cells.resize(1);
    deep_front.cells[0].head=2.0;
    deep_front.cells[0].corners={2,2,2,2};
    const auto deep_build=hybrid::build(deep_front);
    double deep_area=0;
    for(std::size_t i=0;i<deep_build.materials.at(0).size();i+=3){
        const auto &deep_vertices=deep_build.materials.at(0);
        deep_area+=std::abs((deep_vertices[i+1].x-deep_vertices[i].x)*(deep_vertices[i+2].z-deep_vertices[i].z)-
            (deep_vertices[i+1].z-deep_vertices[i].z)*(deep_vertices[i+2].x-deep_vertices[i].x))*0.5;
        for(std::size_t k=0;k<3;++k)
            assert(deep_vertices[i+k].x>=0&&deep_vertices[i+k].x<=1&&deep_vertices[i+k].z>=0&&deep_vertices[i+k].z<=1);
    }
    assert(deep_area>0.25&&deep_area<0.75);
    std::cout<<"V3_HYBRID_I25_DEEP_FRONT_CONTOUR_PASS area="<<deep_area<<" footprint=bounded\\n";
    // A fully open dry recipient is never painted as water. If the
    // authoritative SDF cuts a partial bank in that same dry recipient,
    // only the first 35 cm past the certified wet donor edge may be
    // shown, preserving the exact 1m physical occupancy.
    auto lip_snapshot=left;
    lip_snapshot.surface_floor.assign(9,0.0f);
    lip_snapshot.render_pad=1;
    lip_snapshot.render_sdf.assign(5*5*9,1024);
    auto make_lip=[&](const tp::Snapshot& geometry){
        hybrid::Input in{geometry.origin,std::make_shared<const tp::Result>(tp::extract(geometry)),{},8,{}};
        in.layered=true;in.cells={{0,0,0,8000,0,2.0,{2,2,2,2}}};
        return hybrid::build(in);
    };
    const auto dry_bank=make_lip(lip_snapshot);
    for(const auto &vtx:dry_bank.materials.at(0))assert(vtx.x<=1.000001);
    // Mixed at the far side of x=1 dry/open column, west donor x=0.
    for(int z=0;z<=1;++z)for(int y=0;y<=8;++y)
        lip_snapshot.render_sdf[static_cast<std::size_t>(((z+1)*5+3)*9+y)]=-1024;
    const auto partial_bank=make_lip(lip_snapshot);
    bool extended=false;
    for(const auto &vtx:partial_bank.materials.at(0)){
        if(vtx.x>1.000001){extended=true;assert(vtx.x<=1.920001&&vtx.z>=0&&vtx.z<=1);\n            // 1.0 -> -1.0 SDF on the recipient edge crosses at\n            // 0.5 m, plus exactly 8 cm opaque-terrain overlap.\n            assert(std::abs(vtx.x-1.54)<0.001);}
    }
    assert(extended&&partial_bank.materials.at(0).size()>dry_bank.materials.at(0).size());
    std::cout<<"V3_HYBRID_I25_CERTIFIED_OPEN_BANK_PASS sdf_crossing_m=0.54 physically_dry=1\n";
    // I25: a genuinely SOLID bank has a partial exposed SDF crossing at
    // the water head. The rendered apron must follow the fractional
    // zero contour instead of finishing at the next whole metre.
    auto solid_bank_snapshot=lip_snapshot;
    for(int z=0;z<2;++z)for(int y=0;y<8;++y)
        solid_bank_snapshot.air[static_cast<std::size_t>((z*2+1)*8+y)]=0;
    const auto sdf_bank=make_lip(solid_bank_snapshot);
    bool submetre_contact=false;
    for(const auto &vtx:sdf_bank.materials.at(0)){
        if(vtx.x>1.01&&vtx.x<1.99&&vtx.z>=0.0&&vtx.z<=1.0)
            submetre_contact=true;
    }
    assert(submetre_contact);
    std::cout<<"V3_HYBRID_I25_SOLID_BANK_SDF_CONTOUR_PASS fractional_shore=1\n";
    // Uniform adjacent shallow centers: on their common edge the
    // subcell surface must retain a shared interval, not a point.
    front.cells.push_back({1,0,0,8000,0,0.005,{0.005,0.005,0.005,0.005}});
    const auto strip=hybrid::build(front);
    std::set<double> shared_z;
    for(const auto &p:strip.materials.at(0))if(std::abs(p.x-1)<1e-9)shared_z.insert(p.z);
    assert(shared_z.size()>=3&&*shared_z.begin()<0.5&&*shared_z.rbegin()>0.5);
    std::cout<<"V3_HYBRID_I12_SUBCELL_PASS\n";
    std::cout<<"V3_HYBRID_I11B_TILE_EDGE_PASS\n";
    std::cout<<"V3_HYBRID_I10B_INCREMENTAL_INPUT_PASS\n";
    std::cout<<"V3_HYBRID_I8_BANK_EDGE_PASS\n";
    std::cout<<"V3_HYBRID_I7_GROUPS_PASS\n";
    std::cout<<"V3_HYBRID_I7_IDENTICAL_OUTPUT_PASS\n";
    std::cout<<"V3_HYBRID_I2_SURFACE_PASS shared_edge=1 dry_primary=1 independent_layer=1\n";
    std::cout<<"V3_HYBRID_R1_PASS layers=2 baseline_support_equivalent=1 dry_island_physics=1 mass="<<mass<<" triangles="<<v.size()/3<<" stale_rejected=1\n";
}
