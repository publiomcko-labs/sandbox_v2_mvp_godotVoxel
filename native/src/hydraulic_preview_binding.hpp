#pragma once
#include "clean_hydraulics/preview_link.hpp"
#include "clean_hydraulics/preview_cascade.hpp"
#include "clean_hydraulics/path.hpp"
#include "domain_snapshot_probe.hpp"
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <memory>

namespace godot {
namespace hydraulic_preview_binding {
inline Dictionary profile(const std::vector<sandbox::clean_hydraulics::CellKey>& cells,
        int64_t ceiling,uint64_t revision,int64_t generation,bool fixed_lab=false,bool compact=false){
    using namespace sandbox::clean_hydraulics;
    Dictionary out;out["status"]="INCONCLUSIVE";out["authorized"]=false;out["certified"]=false;
    auto p=preview_capacity(cells,ceiling,revision,fixed_lab?PreviewCapacity::max_lab_cells:PreviewCapacity::max_cells,compact);
    if(!p)return out;
    PackedInt32Array geometry;
    if(geometry.resize(int64_t(p->cells.size()))!=0)return out;
    std::copy(p->cells.begin(),p->cells.end(),geometry.ptrw());
    PackedInt64Array curve;
    for(const auto v:p->ml)curve.push_back(v);
    out["status"]="OBSERVED_PROFILE";out["revision"]=int64_t(revision);out["generation"]=generation;
    out["floor_ticks"]=p->floor_ticks;out["ceiling_ticks"]=p->ceiling_ticks;
    out["capacity_ml"]=p->maximum();out["capacity_samples_ml"]=curve;out["cells"]=geometry;
    if(fixed_lab)out["fixed_lab"]=true;
    if(compact){
        std::vector<int32_t> runs;
        for(const auto& k:cells)append_visual_run(runs,k);
        PackedInt32Array render;
        if(render.resize(int64_t(runs.size()))!=0){out["status"]="INCONCLUSIVE";return out;}
        std::copy(runs.begin(),runs.end(),render.ptrw());
        out["render_boxes"]=render;out["render_stride"]=6;out["cell_stride"]=5;
    }
    return out;
}
inline std::optional<sandbox::clean_hydraulics::PreviewCapacity> read_profile(const Dictionary& d,
        std::vector<sandbox::clean_hydraulics::CellKey>& cells,bool source_only=false){
    using namespace sandbox::clean_hydraulics;
    if(String(d.get("status",""))!="OBSERVED_PROFILE"||bool(d.get("authorized",true))||bool(d.get("certified",true))||
       d.get("cells",Variant()).get_type()!=Variant::PACKED_INT32_ARRAY||
       d.get("capacity_samples_ml",Variant()).get_type()!=Variant::PACKED_INT64_ARRAY)return {};
    const PackedInt32Array coords=d["cells"];
    const PackedInt64Array samples=d["capacity_samples_ml"];
    const auto limit=source_only&&bool(d.get("fixed_lab",false))?PreviewCapacity::max_lab_cells:PreviewCapacity::max_cells;
    const int stride=d.get("cell_stride",4);
    if((stride!=4&&stride!=5&&stride!=6)||(stride>=5&&(!source_only||!bool(d.get("fixed_lab",false))))||
       coords.size()<=0||coords.size()%stride||coords.size()>int64_t(limit*stride)||
       samples.size()<=0||samples.size()>int64_t(PreviewCapacity::max_levels))return {};
    const int64_t rev=d.get("revision",-1);
    if(rev<0||int64_t(d.get("generation",0))<=0)return {};
    if(stride==6){
        if(!bool(d.get("surface_columns",false)))return {};
        std::vector<int32_t> rows(coords.ptr(),coords.ptr()+coords.size());
        auto p=preview_surface_capacity(std::move(rows),int64_t(d.get("ceiling_ticks",0)));
        if(!p||p->floor_ticks!=int64_t(d.get("floor_ticks",0))||p->maximum()!=int64_t(d.get("capacity_ml",0))||
           p->ml.size()!=std::size_t(samples.size()))return {};
        for(int64_t i=0;i<samples.size();++i)if(samples[i]!=p->ml[std::size_t(i)])return {};
        return p;
    }
    for(int64_t i=0;i<coords.size();i+=stride){
        CellKey k;
        if(stride==5&&coords[i+3]>16){
            for(k.level=-1;k.level>=-3&&(16<<(-k.level))!=coords[i+3];--k.level){}
            if(k.level< -3)return {};
        }else while(k.level<=4&&(16>>k.level)!=coords[i+3])++k.level;
        if(stride==5){k.height_ticks=coords[i+4];if(k.height_ticks<=0)return {};}
        if(k.level>4)return {};
        for(int a=0;a<3;++a){
            const auto tick=int64_t(coords[i+a]);
            const auto root=floor_root(tick);
            k.root[a]=static_cast<int32_t>(root);k.offset[a]=static_cast<int>(tick-root*16);
        }
        (void)edge(k);cells.push_back(k);
    }
    auto p=preview_capacity(cells,int64_t(d.get("ceiling_ticks",0)),uint64_t(rev),limit,stride==5);
    if(!p||p->floor_ticks!=int64_t(d.get("floor_ticks",0))||p->maximum()!=int64_t(d.get("capacity_ml",0))||
       p->ml.size()!=std::size_t(samples.size()))return {};
    for(int64_t i=0;i<samples.size();++i)if(samples[i]!=p->ml[std::size_t(i)])return {};
    return p;
}
}
class HydraulicLinkPreview : public RefCounted {
    GDCLASS(HydraulicLinkPreview,RefCounted)
    std::unique_ptr<sandbox::clean_hydraulics::PreviewLink> flow_;
    Ref<DomainSnapshotProbe> implicit_source_,implicit_receiver_;
    std::unique_ptr<sandbox::clean_hydraulics::PreviewCascade> cascade_;
    std::vector<Ref<DomainSnapshotProbe>> cascade_models_;
    const char* merge_reason_="NOT_ATTEMPTED";
    static std::optional<sandbox::clean_hydraulics::PreviewCapacity> implicit_capacity(const Ref<DomainSnapshotProbe>& model,bool allow_large=false){
        if(model.is_null()||!model->water_model_read())return {};
        const auto& profile=model->water_model_read()->profile();
        sandbox::clean_hydraulics::PreviewCapacity p;
        p.floor_ticks=profile.floor_ticks;p.ceiling_ticks=profile.ceiling_ticks;p.ml=profile.ml;p.implicit_sdf=allow_large;
        if(!p.valid())return {};
        return p;
    }
protected:
    static void _bind_methods(){
        ClassDB::bind_method(D_METHOD("configure","source","destination","route","material","head_mm"),&HydraulicLinkPreview::configure);
        ClassDB::bind_method(D_METHOD("configure_source","source","material"),&HydraulicLinkPreview::configure_source);
        ClassDB::bind_method(D_METHOD("configure_implicit_source","model","material"),&HydraulicLinkPreview::configure_implicit_source);
        ClassDB::bind_method(D_METHOD("attach_implicit_receiver","model","steps","length","rate_ml_tick"),&HydraulicLinkPreview::attach_implicit_receiver);
        ClassDB::bind_method(D_METHOD("configure_implicit_cascade","model","material"),&HydraulicLinkPreview::configure_implicit_cascade);
        ClassDB::bind_method(D_METHOD("append_implicit_cascade","model","steps","length","rate_ml_tick"),&HydraulicLinkPreview::append_implicit_cascade);
        ClassDB::bind_method(D_METHOD("append_implicit_branch","parent","model","steps","length","rate_ml_tick"),&HydraulicLinkPreview::append_implicit_branch);
        ClassDB::bind_method(D_METHOD("connect_implicit_receiver","from","to","steps","length","rate_ml_tick","revision","generation","rest"),&HydraulicLinkPreview::connect_implicit_receiver);
        ClassDB::bind_method(D_METHOD("merge_implicit_pair","parent","child","expanded","crossing_upper_ticks"),&HydraulicLinkPreview::merge_implicit_pair);
        ClassDB::bind_method(D_METHOD("merge_implicit_tail","expanded","crossing_upper_ticks"),&HydraulicLinkPreview::merge_implicit_tail);
        ClassDB::bind_method(D_METHOD("implicit_merge_history"),&HydraulicLinkPreview::implicit_merge_history);
        ClassDB::bind_method(D_METHOD("input","command","volume_ml"),&HydraulicLinkPreview::input);
        ClassDB::bind_method(D_METHOD("enable_physical_direct"),&HydraulicLinkPreview::enable_physical_direct);
        ClassDB::bind_method(D_METHOD("input_physical","command","port_ml"),&HydraulicLinkPreview::input_physical);
        ClassDB::bind_method(D_METHOD("step"),&HydraulicLinkPreview::step);
        ClassDB::bind_method(D_METHOD("freeze"),&HydraulicLinkPreview::freeze);
        ClassDB::bind_method(D_METHOD("state"),&HydraulicLinkPreview::state);
        ClassDB::bind_method(D_METHOD("packets"),&HydraulicLinkPreview::packets);
    }
public:
    bool configure(Dictionary src,Dictionary dst,Dictionary route,int64_t material,int64_t head_mm){
        using namespace sandbox::clean_hydraulics;
        if(flow_||cascade_||material<=0||src.get("revision",Variant())!=dst.get("revision",Variant())||src.get("generation",Variant())!=dst.get("generation",Variant()))return false;
        try{
            std::vector<CellKey> a,b;
            auto pa=hydraulic_preview_binding::read_profile(src,a);
            auto pb=hydraulic_preview_binding::read_profile(dst,b);
            if(!pa||!pb)return false;
            a.insert(a.end(),b.begin(),b.end());
            // Reject geometric aliasing in the hypothetical stock accounts.
            CapacityCurve disjoint(std::move(a),uint64_t(int64_t(src["revision"])));
            (void)disjoint;
            PreviewLink::Config c;
            c.material=uint64_t(material);c.source=std::move(*pa);c.destination=std::move(*pb);
            c.mouth_tiles=route.get("mouth_tiles",0);c.section_tiles=route.get("section_tiles",0);
            c.route_steps=route.get("steps",0);c.length_m=route.get("length_m",0.0);c.head_mm=head_mm;
            c.gravity=route.get("gravity",0.0);
            flow_=std::make_unique<PreviewLink>(std::move(c));return true;
        }catch(const std::exception&){return false;}
    }
    bool configure_source(Dictionary src,int64_t material){
        using namespace sandbox::clean_hydraulics;
        if(flow_||cascade_||material<=0)return false;
        try{
            std::vector<CellKey> cells;
            auto p=hydraulic_preview_binding::read_profile(src,cells,true);
            if(!p)return false;
            PreviewLink::Config c;
            c.material=uint64_t(material);c.source_only=true;c.source=std::move(*p);c.mouth_tiles=0;
            flow_=std::make_unique<PreviewLink>(std::move(c));
            return true;
        }catch(const std::exception&){return false;}
    }
    bool configure_implicit_source(const Ref<DomainSnapshotProbe>& model,int64_t material){
        using namespace sandbox::clean_hydraulics;
        if(flow_||cascade_||material<=0)return false;
        try{
            auto p=implicit_capacity(model);if(!p)return false;
            PreviewLink::Config c;c.material=uint64_t(material);c.source_only=true;c.source=std::move(*p);c.mouth_tiles=0;
            flow_=std::make_unique<PreviewLink>(std::move(c));implicit_source_=model;return true;
        }catch(const std::exception&){return false;}
    }
    bool attach_implicit_receiver(const Ref<DomainSnapshotProbe>& model,int64_t steps,double length,int64_t rate_ml_tick){
        if(!flow_||implicit_source_.is_null()||implicit_receiver_.is_valid())return false;
        try{
            if(implicit_source_->water_overlaps(model))return false;
            auto p=implicit_capacity(model);
            if(!p||!flow_->attach_test_receiver(std::move(*p),steps,length,rate_ml_tick))return false;
            implicit_receiver_=model;return true;
        }catch(const std::exception&){return false;}
    }
    bool configure_implicit_cascade(const Ref<DomainSnapshotProbe>& model,int64_t material){
        using namespace sandbox::clean_hydraulics;
        if(flow_||cascade_||material<=0)return false;
        try{
            auto p=implicit_capacity(model,true);if(!p)return false;
            cascade_models_.reserve(PreviewCascade::max_basins);
            auto candidate=std::make_unique<PreviewCascade>(uint64_t(material),std::move(*p));
            cascade_models_.push_back(model);cascade_=std::move(candidate);return true;
        }catch(const std::exception&){return false;}
    }
    bool append_implicit_cascade(const Ref<DomainSnapshotProbe>& model,int64_t steps,double length,int64_t rate_ml_tick){
        if(!cascade_||cascade_models_.empty()||model.is_null())return false;
        try{
            // Check against ALL previously admitted storage at the same
            // epoch. Overlap, stale or invalid model never creates a link.
            for(const auto& previous:cascade_models_)if(previous->water_overlaps(model))return false;
            auto p=implicit_capacity(model,true);
            if(!p||!cascade_->append(std::move(*p),steps,length,rate_ml_tick))return false;
            cascade_models_.push_back(model);return true;
        }catch(const std::exception&){return false;}
    }
    bool append_implicit_branch(int64_t parent,const Ref<DomainSnapshotProbe>& model,int64_t steps,double length,int64_t rate_ml_tick){
        if(!cascade_||parent<0||std::size_t(parent)>=cascade_models_.size()||model.is_null())return false;
        try{
            for(const auto& previous:cascade_models_)if(previous->water_overlaps(model))return false;
            auto p=implicit_capacity(model,true);
            if(!p||!cascade_->append_from(std::size_t(parent),std::move(*p),steps,length,rate_ml_tick))return false;
            cascade_models_.push_back(model);return true;
        }catch(const std::exception&){return false;}
    }
    bool connect_implicit_receiver(int64_t from,int64_t to,int64_t steps,double length,int64_t rate_ml_tick,int64_t revision,int64_t generation,Vector3 rest){
        if(!cascade_||from<0||to<0||std::size_t(from)>=cascade_models_.size()||std::size_t(to)>=cascade_models_.size())return false;
        if(!cascade_models_[std::size_t(to)]->water_contains(revision,generation,rest))return false;
        try{return cascade_->connect(std::size_t(from),std::size_t(to),steps,length,rate_ml_tick);}
        catch(const std::exception&){return false;}
    }
    Ref<DomainSnapshotProbe> merge_implicit_tail(const Ref<DomainSnapshotProbe>& expanded,int64_t upper){
        if(!cascade_||!cascade_->serial()||cascade_models_.size()<2){merge_reason_="INVALID_REQUEST";return {};}
        return merge_implicit_pair(int64_t(cascade_models_.size())-2,int64_t(cascade_models_.size())-1,expanded,upper);
    }
    Ref<DomainSnapshotProbe> merge_implicit_pair(int64_t parent,int64_t child,const Ref<DomainSnapshotProbe>& expanded,int64_t upper){
        merge_reason_="INVALID_REQUEST";
        if(!cascade_||expanded.is_null()||parent<0||child<=0||parent==child||std::size_t(parent)>=cascade_models_.size()||std::size_t(child)>=cascade_models_.size())return {};
        try{
            const auto a=std::size_t(parent),b=std::size_t(child);
            for(std::size_t i=0;i<cascade_models_.size();++i)if(i!=a&&i!=b&&cascade_models_[i]->water_overlaps(expanded)){
                merge_reason_="EXPANDED_COMPONENT_OVERLAPS_UPSTREAM";return {};
            }
            auto joined=expanded->water_coalesce(cascade_models_[a],cascade_models_[b],upper);
            if(joined.is_null()){merge_reason_="CONNECTED_UNION_OR_EPOCH_REJECTED";return {};}
            auto p=implicit_capacity(joined,true);
            if(!p||!cascade_->merge_pair(a,b,std::move(*p))){merge_reason_="LEDGER_OR_LEVEL_REJECTED";return {};}
            cascade_models_[a]=joined;cascade_models_.erase(cascade_models_.begin()+std::ptrdiff_t(b));
            merge_reason_="COMMITTED";return joined;
        }catch(const std::exception&){merge_reason_="RESOURCE_LIMIT";return {};}
    }
    static Array retired_links(const sandbox::clean_hydraulics::PreviewCascade::MergeNode& merge){
        Array result;
        for(const auto& edge:merge.retired_links){
            Dictionary item;item["link_id"]=int64_t(edge.id);item["from_group"]=int64_t(edge.from_group);item["to_group"]=int64_t(edge.to_group);
            item["travel_ticks"]=int64_t(edge.delay);item["rate_ml_tick"]=cascade_->physical_direct()?int64_t(0):edge.quota;item["length_m"]=edge.length;
            item["emitted_ml"]=edge.emitted;item["arrived_ml"]=edge.arrived;result.push_back(item);
        }
        return result;
    }
    Array implicit_merge_history()const{
        Array result;if(!cascade_)return result;
        for(const auto& merge:cascade_->merge_history()){
            Dictionary node;node["group"]=int64_t(merge.group);node["left"]=int64_t(merge.left);node["right"]=int64_t(merge.right);
            node["stock_ml"]=merge.stock;node["ceiling_ticks"]=merge.ceiling_ticks;node["retired_links"]=retired_links(merge);result.push_back(node);
        }
        return result;
    }
    int64_t input(int64_t command,int64_t volume_ml){
        using namespace sandbox::clean_hydraulics;
        if(command<=0)return int64_t(LedgerResult::Invalid);
        if(cascade_){
            try{return int64_t(cascade_->input(uint64_t(command),volume_ml));}
            catch(const std::exception&){cascade_->freeze();return int64_t(LedgerResult::ResourceLimit);}
        }
        if(!flow_)return int64_t(LedgerResult::Invalid);
        try{return int64_t(flow_->input(uint64_t(command),volume_ml));}
        catch(const std::exception&){flow_->freeze();return int64_t(LedgerResult::ResourceLimit);}
    }
    bool enable_physical_direct(){
        if(!cascade_)return false;
        try{return cascade_->enable_physical_direct();}
        catch(const std::exception&){cascade_->freeze();return false;}
    }
    int64_t input_physical(int64_t command,const PackedInt64Array& amounts){
        using namespace sandbox::clean_hydraulics;
        if(!cascade_||command<=0||amounts.size()>16)return int64_t(LedgerResult::Invalid);
        try{
            std::vector<std::int64_t> values;
            for(int64_t i=0;i<amounts.size();++i)values.push_back(amounts[i]);
            return int64_t(cascade_->input_physical(uint64_t(command),values));
        }catch(const std::exception&){cascade_->freeze();return int64_t(LedgerResult::ResourceLimit);}
    }
    bool step(){
        if(cascade_){
            try{return cascade_->advance();}
            catch(const std::exception&){cascade_->freeze();return false;}
        }
        if(!flow_)return false;
        try{return flow_->advance();}
        catch(const std::exception&){flow_->freeze();return false;}
    }
    void freeze(){if(flow_)flow_->freeze();if(cascade_)cascade_->freeze();}
    Dictionary state()const{
        Dictionary d;d["status"]="IDLE";d["authorized"]=false;d["certified"]=false;d["transfer_authorized"]=false;
        if(cascade_){
            const auto s=cascade_->state();
            d["status"]=s.frozen?"FROZEN":"EXPERIMENTAL";d["source_only"]=s.basins.size()==1;
            d["material"]=int64_t(cascade_->material());d["tick"]=int64_t(s.tick);d["tick_ms"]=100;
            d["source_capacity_ml"]=s.basins.front().capacity;d["source_ml"]=s.basins.front().stock;
            d["source_height_m"]=s.basins.front().height;d["pending_ml"]=s.pending;d["transit_ml"]=s.transit;
            d["input_ml"]=s.input;d["output_ml"]=int64_t(0);d["total_ml"]=s.total;
            d["capacity_ml"]=s.capacity;d["remaining_ml"]=s.remaining;d["conserved"]=s.conserved;d["full"]=s.full;
            d["serial"]=cascade_->serial();d["basin_count"]=int64_t(s.basins.size());d["link_count"]=int64_t(cascade_->edges().size());
            d["source_identity"]=int64_t(cascade_->source_identity());d["source_group"]=int64_t(cascade_->source_group());
            const auto& history=cascade_->merge_history();d["merge_count"]=int64_t(history.size());d["merge_reason"]=merge_reason_;
            if(!history.empty()){
                const auto& merge=history.back();Dictionary last;
                last["group"]=int64_t(merge.group);last["left"]=int64_t(merge.left);last["right"]=int64_t(merge.right);
                last["stock_ml"]=merge.stock;last["ceiling_ticks"]=merge.ceiling_ticks;last["retired_links"]=retired_links(merge);d["last_merge"]=last;
            }
            Array basins,links;
            for(const auto& basin:s.basins){
                Dictionary item;item["stock_ml"]=basin.stock;item["capacity_ml"]=basin.capacity;
                item["pending_ml"]=basin.pending;item["height_m"]=basin.height;item["group_id"]=int64_t(basin.group);basins.push_back(item);
            }
            for(const auto& edge:cascade_->edges()){
                Dictionary item;item["from"]=int64_t(edge.from);item["to"]=int64_t(edge.to);item["link_id"]=int64_t(edge.owner);item["travel_ticks"]=int64_t(edge.delay);item["rate_ml_tick"]=cascade_->physical_direct()?int64_t(0):edge.quota;
                item["length_m"]=edge.length;item["emitted_ml"]=edge.emitted;item["arrived_ml"]=edge.arrived;links.push_back(item);
            }
            d["basins"]=basins;d["links"]=links;
            d["rate_model"]=cascade_->physical_direct()?"PHYSICAL_DIRECT_OBSERVED_SCOUT_DELAY":"DECLARED_LAB_RATE_OBSERVED_SCOUT_DELAY";d["global_bottleneck_proven"]=false;
            return d;
        }
        if(!flow_)return d;
        const auto s=flow_->state();const auto& c=flow_->config();
        d["status"]=s.frozen?"FROZEN":"EXPERIMENTAL";d["source_only"]=c.source_only;
        d["material"]=int64_t(c.material);d["tick"]=int64_t(s.tick);d["tick_ms"]=100;
        d["travel_ticks"]=int64_t(s.travel_ticks);d["route_time_s"]=double(c.route_steps)/120.0;
        d["route_length_m"]=c.length_m;d["head_boundary_mm"]=c.head_mm;d["net_head_m"]=s.net_head;
        d["source_capacity_ml"]=c.source.maximum();d["destination_capacity_ml"]=c.destination.maximum();
        d["source_ml"]=s.source;d["pending_ml"]=s.pending;d["transit_ml"]=s.transit;d["destination_ml"]=s.destination;
        d["destination_committed_ml"]=s.committed;d["input_ml"]=s.incoming;d["output_ml"]=s.outgoing;d["total_ml"]=s.total;
        d["source_height_m"]=s.source_height;d["destination_height_m"]=s.destination_height;d["committed_height_m"]=s.committed_height;
        d["emitted_ml"]=s.emitted;d["arrived_ml"]=s.arrived;d["q_weir_ul_s"]=s.q_weir_ul_s;
        d["q_channel_ul_s"]=s.q_channel_ul_s;d["q_effective_ul_s"]=s.q_effective_ul_s;
        d["remainder"]=s.remainder;d["conserved"]=s.conserved;
        d["rate_model"]=c.source_only?"NO_OBSERVED_LINK":flow_->controlled_test_link()?"DECLARED_LAB_RATE_OBSERVED_SCOUT_DELAY":"HYPOTHETICAL_IMPOSED_HEAD_LOCAL_AXIAL_APERTURE";
        d["global_bottleneck_proven"]=false;
        return d;
    }
    Array packets()const{
        Array out;
        if(cascade_){
            const auto& edges=cascade_->edges();
            for(std::size_t i=0;i<edges.size();++i){
                for(const auto& packet:edges[i].packets){
                    Dictionary item;item["link"]=int64_t(i);item["departure_tick"]=int64_t(packet.departure);
                    item["due_tick"]=int64_t(packet.due);item["volume_ml"]=packet.ml;item["target"]=int64_t(packet.target);out.push_back(item);
                }
            }
            return out;
        }
        if(!flow_)return out;
        for(const auto& p:flow_->packets()){
            Dictionary d;d["departure_tick"]=int64_t(p.departure);d["due_tick"]=int64_t(p.due);
            d["volume_ml"]=p.ml;out.push_back(d);
        }
        return out;
    }
};
}
