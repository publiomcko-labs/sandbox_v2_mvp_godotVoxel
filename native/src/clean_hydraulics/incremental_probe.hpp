#pragma once
#include "snapshot_probe.hpp"
#include "dependencies.hpp"
#include "containment.hpp"
#include <optional>
#include <chrono>
namespace sandbox::clean_hydraulics {
// Fixed immutable snapshot; caller must check live availability each step.
class IncrementalProbe {
    using Clock=std::chrono::steady_clock;
    AllocationStats allocation_;
    std::vector<std::uint8_t,MeteredAllocator<std::uint8_t>> bytes_;
    std::size_t sdf_reads_=0,capacity_ops_=0;
    Sdf16Capture capture_;
    RecordingField recorder_;
    DemandDiscovery discovery_;
    std::int64_t ceiling_;
    ProbeResult result_;
    bool progressive_=false, sealed_=false;
    std::int64_t max_ceiling_=0;
    bool expandable_=false;
    bool clip_free_at_ceiling_=false;
    Envelope envelope_;
    std::vector<std::uint8_t,MeteredAllocator<std::uint8_t>> growth_bytes_{MeteredAllocator<std::uint8_t>(&allocation_)};
    Sdf16Capture growth_capture_{};
    std::size_t growth_cursor_=0;
    bool growth_pending_=false;
    std::optional<SolidShellProof> shell_;
    bool shell_phase_=false;
    bool terminal_=false;
    bool capacity_phase_=false;
    decltype(std::declval<const DemandDiscovery&>().admitted().begin()) cursor_;
    std::int64_t ticks_=0;
    std::uint64_t observation_version_=1;
public:
    // Fixed-height visual observations may be long and shallow rather than
    // cubic. Bound actual sample storage, not the horizontal distance.
    // All authoritative / historical probe paths retain their 32-axis cap.
    static constexpr std::int64_t max_lab_snapshot_samples=262144;
    static bool snapshot_shape_allowed(std::array<std::int64_t,3> size,bool fixed_lab){
        std::int64_t count=1;
        for(auto n:size){
            if(n<2||(!fixed_lab&&n>32)||n>max_lab_snapshot_samples/count)return false;
            count*=n;
        }
        return true;
    }
    static bool envelope_shape_allowed(Envelope e,bool fixed_lab){
        return snapshot_shape_allowed({std::int64_t(e.hi[0])-e.lo[0]+2,std::int64_t(e.hi[1])-e.lo[1]+2,std::int64_t(e.hi[2])-e.lo[2]+2},fixed_lab);
    }
    struct Step { ProbeResult result; std::size_t operations=0; std::int64_t discovery_us=0,capacity_us=0; };
    IncrementalProbe(const Sdf16Capture& c,TickPoint seed,Envelope e,std::int64_t ceiling,bool prove_shell=false,bool progressive=false,bool expandable=false,bool witness=false,bool clip_free_at_ceiling=false,bool compact_lab=false):bytes_(c.bytes.begin(),c.bytes.end(),MeteredAllocator<std::uint8_t>(&allocation_)),capture_(c),recorder_(c.revision,clip_free_at_ceiling?32768:4096,&allocation_),discovery_(seed,e,c.revision,clip_free_at_ceiling?DemandDiscovery::max_records:65536,&allocation_,true,true,true,expandable,witness,clip_free_at_ceiling,clip_free_at_ceiling,compact_lab),ceiling_(ceiling),progressive_(progressive),max_ceiling_((std::int64_t(e.hi[1])+1)*16),expandable_(expandable),clip_free_at_ceiling_(clip_free_at_ceiling),envelope_(e){if(clip_free_at_ceiling&&(!progressive||!expandable||!witness||prove_shell))throw std::invalid_argument("fixed visual clip only");if(expandable_&&(!progressive_||!fits_capture(e)))throw std::invalid_argument("expandable probe bounds");if(progressive_&&(prove_shell||ceiling>max_ceiling_||ceiling<=seed[1]))throw std::invalid_argument("progressive probe bounds");capture_.bytes=bytes_;result_.state=DemandState::Pending;if(prove_shell){shell_.emplace(e,c.revision,ceiling);if(!shell_->interior_seed(seed))shell_.reset();}}
    IncrementalProbe(const IncrementalProbe&)=delete;
    IncrementalProbe& operator=(const IncrementalProbe&)=delete;
    const AllocationStats& allocation() const{return allocation_;}
    const DiscoveryCounters& counters() const{return discovery_.counters();}
    std::size_t sdf_reads() const{return sdf_reads_;}
    std::size_t capacity_ops() const{return capacity_ops_;}
    std::size_t seen_count() const{return discovery_.seen_count();}
    std::size_t seen_limit() const{return discovery_.seen_limit();}
    std::size_t admitted_count()const{return discovery_.admitted().size();}
    std::size_t pending_count()const{return discovery_.pending();}
    std::size_t resolved_count()const{return discovery_.resolved_count();}
    std::size_t outside_count()const{return discovery_.outside_count();}
    std::size_t activation_rewinds()const{return discovery_.activation_rewinds();}
    bool fixed_visual_level()const{return clip_free_at_ceiling_;}
    bool compact_lab()const{return discovery_.compact_lab();}
    std::size_t preview_cell_limit()const{return fixed_visual_level()?DemandDiscovery::max_records:65536;}
    const char* resource_reason()const{
        if(result_.state!=DemandState::ResourceLimit)return "";
        return recorder_.failed()?"DEPENDENCY_ROOT_LIMIT":"DISCOVERY_RECORD_LIMIT";
    }
    // Progressive probes retain the same immutable snapshot and discovery queue.
    // Intermediate levels are diagnostic only; sealing is irreversible.
    enum class CaptureGrowth { Pending, Ready, Rejected, Changed, Stale };
    bool begin_capture_growth(const Sdf16Capture& next){
        if(!expandable_||sealed_||growth_pending_||!terminal_||result_.state!=DemandState::LevelReached||!next.available||next.revision!=capture_.revision)return false;
        if(!snapshot_shape_allowed({next.size[0],next.size[1],next.size[2]},clip_free_at_ceiling_))return false;
        std::int64_t count=1;bool larger=false;
        for(int i=0;i<3;++i){
            if(next.origin[i]>capture_.origin[i]||std::int64_t(next.origin[i])+next.size[i]<std::int64_t(capture_.origin[i])+capture_.size[i])return false;
            larger=larger||next.size[i]>capture_.size[i];count*=next.size[i];
        }
        if(!larger||next.bytes.size()!=static_cast<std::size_t>(count*2))return false;
        growth_bytes_.assign(next.bytes.begin(),next.bytes.end());
        growth_capture_=next;growth_capture_.bytes=growth_bytes_;growth_cursor_=0;growth_pending_=true;++observation_version_;return true;
    }
    CaptureGrowth advance_capture_growth(std::uint64_t revision,bool available,std::size_t budget,std::int64_t time_us){
        if(!growth_pending_||!budget||budget>4096||time_us<1||time_us>2000)return CaptureGrowth::Rejected;
        auto reject=[&](CaptureGrowth state){growth_pending_=false;growth_capture_={};growth_bytes_.clear();terminal_=true;result_={};result_.state=state==CaptureGrowth::Stale?DemandState::Stale:DemandState::Unknown;return state;};
        if(revision!=capture_.revision)return reject(CaptureGrowth::Stale);
        if(!available)return reject(CaptureGrowth::Changed);
        const auto start=Clock::now();
        const auto sx=static_cast<std::size_t>(capture_.size[0]),sy=static_cast<std::size_t>(capture_.size[1]);
        while(budget--&&growth_cursor_<bytes_.size()/2&&std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count()<time_us){
            const auto i=growth_cursor_++;
            const auto x=static_cast<std::int64_t>((i/sy)%sx)+capture_.origin[0]-growth_capture_.origin[0];
            const auto y=static_cast<std::int64_t>(i%sy)+capture_.origin[1]-growth_capture_.origin[1];
            const auto z=static_cast<std::int64_t>(i/(sx*sy))+capture_.origin[2]-growth_capture_.origin[2];
            const auto j=static_cast<std::size_t>(2*((z*growth_capture_.size[0]+x)*growth_capture_.size[1]+y));
            if(bytes_[2*i]!=growth_bytes_[j]||bytes_[2*i+1]!=growth_bytes_[j+1])return reject(CaptureGrowth::Changed);
        }
        if(growth_cursor_<bytes_.size()/2)return CaptureGrowth::Pending;
        bytes_.swap(growth_bytes_);capture_=growth_capture_;capture_.bytes=bytes_;
        growth_capture_={};growth_bytes_.clear();growth_pending_=false;return CaptureGrowth::Ready;
    }
    bool fits_capture(Envelope e)const{
        if(!envelope_shape_allowed(e,clip_free_at_ceiling_))return false;
        for(int i=0;i<3;++i)if(e.lo[i]>e.hi[i]||e.lo[i]<capture_.origin[i]||std::int64_t(e.hi[i])>=std::int64_t(capture_.origin[i])+capture_.size[i]-1)return false;
        return true;
    }
    bool expand_envelope(Envelope next,std::uint64_t revision,bool available){
        if(!expandable_||sealed_||growth_pending_||!terminal_||result_.state!=DemandState::LevelReached||revision!=capture_.revision||!available||!fits_capture(next))return false;
        if(!discovery_.expand_envelope(next,revision))return false;
        ++observation_version_;
        envelope_=next;max_ceiling_=(std::int64_t(next.hi[1])+1)*16;
        terminal_=false;capacity_phase_=false;ticks_=0;result_={};result_.state=DemandState::Pending;return true;
    }
    enum class GrowthState { Expanded, NoFrontier, Limit, Rejected, CaptureRequired };
    // Request only the next frontier-directed envelope, not the entire
    // authorized search volume. Caller obtains bytes from the GEO owner.
    std::optional<Envelope> capture_request(Envelope allowed,std::uint64_t revision,bool available)const{
        if(!expandable_||sealed_||growth_pending_||!terminal_||result_.state!=DemandState::LevelReached||revision!=capture_.revision||!available)return {};
        if(!envelope_shape_allowed(allowed,clip_free_at_ceiling_))return {};
        for(int i=0;i<3;++i)if(allowed.lo[i]>envelope_.lo[i]||allowed.hi[i]<envelope_.hi[i])return {};
        auto next=discovery_.expansion_target(allowed);
        if(!next||fits_capture(*next))return {};
        // Preserve all previous samples, including any pre-captured halo.
        for(int i=0;i<3;++i){
            next->lo[i]=std::min(next->lo[i],capture_.origin[i]);
            const auto old_hi=std::int64_t(capture_.origin[i])+capture_.size[i]-2;
            if(old_hi>std::numeric_limits<std::int32_t>::max())return {};
            next->hi[i]=std::max(next->hi[i],static_cast<std::int32_t>(old_hi));
        }
        if(!envelope_shape_allowed(*next,clip_free_at_ceiling_))return {};
        return next;
    }
    // One bounded policy decision per completed level. NoFrontier is not
    // containment: mixed geometry and higher levels still require proof.
    GrowthState grow_at_level(Envelope allowed,std::uint64_t revision,bool available){
        if(!expandable_||sealed_||growth_pending_||!terminal_||result_.state!=DemandState::LevelReached||revision!=capture_.revision||!available)return GrowthState::Rejected;
        if(!envelope_shape_allowed(allowed,clip_free_at_ceiling_))return GrowthState::Rejected;
        for(int i=0;i<3;++i)if(allowed.lo[i]>envelope_.lo[i]||allowed.hi[i]<envelope_.hi[i])return GrowthState::Rejected;
        if(!result_.boundary_at_level)return GrowthState::NoFrontier;
        const auto next=discovery_.expansion_target(allowed);
        if(!next)return GrowthState::Limit;
        if(!fits_capture(*next))return capture_request(allowed,revision,available)?GrowthState::CaptureRequired:GrowthState::Limit;
        return expand_envelope(*next,revision,available)?GrowthState::Expanded:GrowthState::Rejected;
    }
    enum class AutoState { Pending, NoFrontier, Limit, Rejected, Failed, CaptureRequired };
    struct AutoStep { Step work; AutoState state=AutoState::Pending; };
    // Caller drives one bounded step per scheduling opportunity. Reserve
    // one operation for the constant-size policy decision.
    AutoStep advance_auto(Envelope allowed,std::uint64_t revision,bool available,std::size_t budget,std::int64_t time_us){
        if(budget<2||budget>4096||time_us<1||time_us>2000)throw std::invalid_argument("auto budget");
        AutoStep out;
        out.work=advance(revision,available,budget-1,time_us);
        if(out.work.result.state==DemandState::Pending)return out;
        if(out.work.result.state!=DemandState::LevelReached){out.state=AutoState::Failed;return out;}
        ++out.work.operations;
        switch(grow_at_level(allowed,revision,available)){
            case GrowthState::Expanded:out.work.result={};out.work.result.state=DemandState::Pending;break;
            case GrowthState::NoFrontier:out.state=AutoState::NoFrontier;break;
            case GrowthState::Limit:out.state=AutoState::Limit;break;
            case GrowthState::CaptureRequired:out.state=AutoState::CaptureRequired;break;
            case GrowthState::Rejected:out.state=AutoState::Rejected;break;
        }
        return out;
    }
    bool raise_ceiling(std::int64_t next,std::uint64_t revision,bool available){
        if(clip_free_at_ceiling_||!progressive_||sealed_||growth_pending_||!terminal_||result_.state!=DemandState::LevelReached||revision!=capture_.revision||!available||next<=ceiling_||next>max_ceiling_)return false;
        ++observation_version_;ceiling_=next;terminal_=false;capacity_phase_=false;ticks_=0;result_={};result_.state=DemandState::Pending;return true;
    }
    bool seal_level(std::uint64_t revision,bool available){
        if(clip_free_at_ceiling_||!progressive_||sealed_||growth_pending_||!terminal_||result_.state!=DemandState::LevelReached||revision!=capture_.revision||!available||!result_.leaves)return false;
        ++observation_version_;sealed_=true;return true;
    }
    // Diagnostic snapshot only: does not seal or enable publication.
    // Copy is explicitly bounded; caller must revalidate live revision and
    // generation and discard the snapshot before raising or growing.
    bool observation_cells(std::vector<CellKey>& cells,Envelope& envelope,
        std::int64_t& ceiling,std::uint64_t revision,bool available,std::size_t limit)const{
        if(compact_lab()||!progressive_||sealed_||growth_pending_||!terminal_||
           result_.state!=DemandState::LevelReached||revision!=capture_.revision||
           !available||!limit||limit>4096||!result_.leaves||result_.leaves>limit)return false;
        std::vector<CellKey> next;next.reserve(result_.leaves);
        for(const auto& item:discovery_.admitted())next.push_back(item.second);
        cells.swap(next);envelope=envelope_;ceiling=ceiling_;return true;
    }
    // Borrow only for synchronous observation while the completed probe is
    // retained. No caller-owned capture or publication authority.
    // Bounded presentation may sample admitted FREE leaves during growth;
    // this does not make a partial discovery eligible for proof/export.
    const DemandDiscovery* preview_discovery(std::uint64_t revision,bool available)const{
        if(!progressive_||!expandable_||sealed_||growth_pending_||!available||
           revision!=capture_.revision||
           (terminal_&&result_.state!=DemandState::LevelReached))return nullptr;
        return &discovery_;
    }
    const DemandDiscovery* observation_discovery(std::uint64_t revision,bool available)const{
        if(compact_lab()||!progressive_||sealed_||growth_pending_||!terminal_||
           result_.state!=DemandState::LevelReached||revision!=capture_.revision||
           !available||!result_.leaves)return nullptr;
        return &discovery_;
    }
    // Full, bounded *presentation* profile of a completed observation.
    // Preserve observation_cells()'s old 4096-leaf contract for proof clients.
    // Never export an incomplete/truncated discovery or a stale epoch.
    bool preview_profile_cells(std::vector<CellKey>& cells,std::int64_t& ceiling,
        std::uint64_t revision,bool available,std::size_t limit)const{
        const auto* d=observation_discovery(revision,available);
        if(!d||!limit||limit>preview_cell_limit()||result_.leaves>limit||
            d->admitted().size()!=result_.leaves)return false;
        std::vector<CellKey> next;next.reserve(result_.leaves);
        for(const auto& item:d->admitted())next.push_back(item.second);
        cells.swap(next);ceiling=ceiling_;return true;
    }
    // A borrowed level is valid only for this exact completed observation.
    // The existing 4096-cell copy contract remains unchanged. The scanner
    // may instead walk the already bounded retained discovery in place.
    std::uint64_t observation_version()const{return observation_version_;}
    Envelope observation_envelope()const{return envelope_;}
    FieldCell observation_field(const Root& root,std::uint64_t revision)const{
        return observation_discovery(revision,true)?capture_.read(root,revision):FieldCell{};
    }
    bool observation_capture_matches(const Sdf16Capture& c)const{
        return observation_discovery(c.revision,c.available)&&c.origin==capture_.origin&&
            c.size==capture_.size&&c.bytes.size()==bytes_.size()&&
            std::equal(c.bytes.begin(),c.bytes.end(),bytes_.begin());
    }
    bool export_ready()const{return !growth_pending_&&terminal_&&result_.state==DemandState::LevelReached&&(!progressive_||sealed_);}
    // Cooperative export. The caller retains the immutable terminal probe
    // until export completes; draining invalidates the export immediately.
    class Export {
        const IncrementalProbe& probe_;
        decltype(std::declval<const DemandDiscovery&>().admitted().begin()) cell_;
        std::optional<decltype(std::declval<const RecordingField&>().reads()->begin())> read_;
        bool ready_=false;
        bool eligible_=false;
    public:
        std::vector<CellKey> cells;
        std::map<DependencyRoot,FieldCell> reads;
        explicit Export(const IncrementalProbe& probe):probe_(probe),cell_(probe.discovery_.admitted().begin()),eligible_(probe.export_ready()){
            if(const auto* source=probe.recorder_.reads())read_=source->begin();
        }
        DependencyState advance(std::uint64_t revision,std::size_t budget){
            if(!eligible_||!probe_.export_ready()||
                revision!=probe_.capture_.revision)return DependencyState::Stale;
            const auto* source=probe_.recorder_.reads();
            if(!source||!read_||source->empty()||!probe_.result_.leaves)return DependencyState::Changed;
            if(ready_)return DependencyState::Ready;
            while(budget&&cell_!=probe_.discovery_.admitted().end()){
                cells.push_back(cell_->second);++cell_;--budget;
            }
            while(budget&&*read_!=source->end()){
                reads.emplace((*read_)->first,(*read_)->second);++*read_;--budget;
            }
            ready_=cell_==probe_.discovery_.admitted().end()&&*read_==source->end();
            return ready_?DependencyState::Ready:DependencyState::Pending;
        }
    };
    // Bounded export for structural publication; never export a partial discovery.
    bool publication_data(std::vector<CellKey>& cells,std::map<DependencyRoot,FieldCell>& reads,
        std::uint64_t revision,std::size_t limit)const{
        if(!export_ready()||revision!=capture_.revision||
            !limit||result_.leaves>limit||result_.reads>limit||!result_.leaves)return false;
        const auto* recorded=recorder_.reads();
        if(!recorded||recorded->empty())return false;
        std::vector<CellKey> next;
        std::map<DependencyRoot,FieldCell> proof;
        for(const auto& item:discovery_.admitted())next.push_back(item.second);
        for(const auto& item:*recorded)proof.emplace(item.first,item.second);
        cells.swap(next);reads.swap(proof);return true;
    }
    bool drain(std::size_t budget,std::int64_t time_us){
        ++observation_version_;growth_pending_=false;growth_capture_={};growth_bytes_.clear();
        terminal_=true;result_={};result_.state=DemandState::Stale;
        const auto start=Clock::now();
        while(budget-- && std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count()<time_us){if(discovery_.drain_one())return true;}
        return false;
    }
    Step advance(std::uint64_t revision,bool available,std::size_t budget,std::int64_t time_us){
        if(!budget||budget>4096||time_us<1||time_us>2000)throw std::invalid_argument("step budget");
        Step s; const auto start=Clock::now();
        if(revision!=capture_.revision||!available){result_={};result_.state=revision!=capture_.revision?DemandState::Stale:DemandState::Unknown;terminal_=true;}
        if(growth_pending_){if(revision!=capture_.revision||!available){growth_pending_=false;growth_capture_={};growth_bytes_.clear();}else{s.result=result_;s.result.state=DemandState::Pending;return s;}}
        // Only this probe owns immutable bytes. Keep RecordingField's mutable-provider
        // contradiction checks unchanged; reuse its authenticated read map here.
        auto provider=[&](const Root& r)->FieldCell {
            if(!available||revision!=capture_.revision||!capture_.available)return {};
            if(const auto* reads=recorder_.reads()){
                const auto it=reads->find(r);
                if(it!=reads->end())return it->second;
            }
            return recorder_.read(r,[&](const Root& q){++sdf_reads_;return capture_.read(q,revision);});
        };
        while(!terminal_&&s.operations<budget&&std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count()<time_us){
            const auto t=Clock::now(); ++s.operations;
            if(shell_phase_){
                const auto state=shell_->advance(provider,revision,1);
                if(recorder_.failed()){result_.state=DemandState::ResourceLimit;terminal_=true;}
                else if(state!=ContainmentState::Pending){result_.solid_shell_proven=state==ContainmentState::Contained;result_.state=DemandState::LevelReached;terminal_=true;}
                s.discovery_us+=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-t).count();
            }else if(!capacity_phase_){
                auto state=discovery_.advance(provider,revision,ceiling_,1);
                if(recorder_.failed())state=DemandState::ResourceLimit;
                if(state==DemandState::LevelReached){capacity_phase_=true;cursor_=discovery_.admitted().begin();}
                else if(state!=DemandState::Pending){result_.state=state;terminal_=true;}
                s.discovery_us+=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-t).count();
            }else{
                ++capacity_ops_;
                if(cursor_==discovery_.admitted().end()){
                    result_.state=DemandState::LevelReached;result_.leaves=discovery_.admitted().size();result_.capacity_ml=ticks_*1000000/4096;
                    if(shell_&&result_.leaves&&!discovery_.touches_envelope_at_level()){shell_phase_=true;result_.state=DemandState::Pending;}else terminal_=true;
                }else{const auto& k=cursor_->second;const auto n=std::int64_t(edge(k));ticks_+=n*n*extent(k,1);++cursor_;}
                s.capacity_us+=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-t).count();
            }
        }
        if(const auto* reads=recorder_.reads())result_.reads=reads->size();
        result_.boundary=discovery_.touches_envelope();result_.boundary_at_level=discovery_.touches_envelope_at_level();result_.mixed=discovery_.unresolved_mixed();s.result=result_;return s;
    }
};
}
