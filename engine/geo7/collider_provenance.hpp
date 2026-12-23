#pragma once
#include "availability_journal.hpp"
#include <cstdint>

namespace geo7 {

// Core contract for transporting a mesh's provenance. The engine adapter
// must produce these values at the actual task/copy/install/physics paths;
// a data journal generation alone is never a collider receipt.
struct ColliderEpoch {
 Journal<>::State storage{};
 uint64_t edit_sequence=0, configuration_sequence=0;
 bool edit_writing=false, configuration_writing=false;
};
inline bool same_collider_epoch(const ColliderEpoch &a,const ColliderEpoch &b) {
 return Journal<>::usable(a.storage,b.storage) &&
  a.edit_sequence!=0 && a.edit_sequence==b.edit_sequence &&
  a.configuration_sequence!=0 && a.configuration_sequence==b.configuration_sequence &&
  !a.edit_writing && !b.edit_writing && !a.configuration_writing && !b.configuration_writing;
}
struct ColliderBlockKey {
 int32_t x=0,y=0,z=0;
 uint8_t lod=0;
 bool operator==(const ColliderBlockKey &b) const {
  return x==b.x && y==b.y && z==b.z && lod==b.lod;
 }
};
enum class ColliderOutput { Unknown, Shape, ExplicitEmpty };
enum class ColliderStage { Unobserved, Requested, Built, Deferred, Installed };

struct ColliderBuildReceipt {
 ColliderBlockKey block{};
 uint64_t request=0;
 ColliderEpoch selection{}, before_copy{}, after_copy{};
 // Engine-owned immutable padded input witness. Its ID is not an SDF
 // hash or a caller assertion: query must revalidate exact bytes.
 uint64_t input_witness=0;
 bool padded_input_complete=false;
 ColliderOutput output=ColliderOutput::Unknown;
};
struct ColliderInstallReceipt {
 ColliderBlockKey block{};
 uint64_t request=0;
 ColliderEpoch epoch{};
 // Physics synchronization sequence observed at installation, not time.
 uint64_t physics_sequence=0, world=0, body=0, shape=0, transform=0;
 uint32_t layer=0;
 bool active=false;
 ColliderOutput output=ColliderOutput::Unknown;
};
struct ColliderPhysicsReceipt {
 uint64_t sequence=0, world=0, body=0, shape=0, transform=0;
 uint32_t layer=0;
 bool active=false, observed=false;
 ColliderOutput output=ColliderOutput::Unknown;
};

// Per mesh block, including explicit empty results for which no visual
// block exists. Main-thread owner; async tasks return value receipts.
// It is intentionally not an engine lock, authority or contact solver.
class ColliderBlockWitness {
 const ColliderBlockKey key_;
 uint64_t request_=0;
 ColliderEpoch epoch_{};
 ColliderBuildReceipt build_{};
 ColliderInstallReceipt install_{};
 ColliderStage stage_=ColliderStage::Unobserved;
public:
 explicit ColliderBlockWitness(ColliderBlockKey key):key_(key){}
 ColliderStage stage() const {return stage_;}
 uint64_t request() const {return request_;}
 void invalidate(){
  stage_=ColliderStage::Unobserved;build_={};install_={};
 }
 // Start before selecting the actual padded block references. Any newer
 // queued request invalidates prior installed evidence, not the collider.
 bool begin(uint64_t request,const ColliderEpoch &epoch){
  if(!request||request<=request_)return false;
  invalidate();request_=request;
  if(key_.lod!=0||!same_collider_epoch(epoch,epoch))return false;
  epoch_=epoch;stage_=ColliderStage::Requested;return true;
 }
 // Result corresponds to the exact selection and stable copy of the input
 // that was actually meshed. Never attach stamps to visual-only guesses.
 bool built(const ColliderBuildReceipt &r,const ColliderEpoch &now){
  if(!(r.block==key_)||r.request!=request_||stage_!=ColliderStage::Requested)return false;
  if(!r.input_witness||!r.padded_input_complete||r.output==ColliderOutput::Unknown||
     !same_collider_epoch(epoch_,r.selection)||!same_collider_epoch(epoch_,r.before_copy)||
     !same_collider_epoch(epoch_,r.after_copy)||!same_collider_epoch(epoch_,now)){
   invalidate();return false;
  }
  build_=r;stage_=ColliderStage::Built;return true;
 }
 bool defer(uint64_t request,const ColliderEpoch &now){
  if(request!=request_||stage_!=ColliderStage::Built)return false;
  if(!same_collider_epoch(epoch_,now)){invalidate();return false;}
  stage_=ColliderStage::Deferred;return true;
 }
 // Record only after actual shape replacement or explicit empty removal.
 // A deferred result, failed install, disabled body or absent mesh alone
 // cannot be promoted. Physics sync/readback is a different gate.
 bool installed(const ColliderInstallReceipt &r,const ColliderEpoch &now){
  if(!(r.block==key_)||r.request!=request_||
     (stage_!=ColliderStage::Built&&stage_!=ColliderStage::Deferred))return false;
  const bool shape_ids=r.output==ColliderOutput::Shape&&r.body!=0&&r.shape!=0;
  const bool empty_ids=r.output==ColliderOutput::ExplicitEmpty&&!r.body&&!r.shape;
  if(!same_collider_epoch(epoch_,r.epoch)||!same_collider_epoch(epoch_,now)||
     !r.world||!r.transform||!r.active||r.output!=build_.output||
     (!shape_ids&&!empty_ids)||(shape_ids&&!r.layer)){
   invalidate();return false;
  }
  install_=r;stage_=ColliderStage::Installed;return true;
 }
 // Engine must observe actual physics state at a later synchronization
 // and compare the retained padded bytes against current authoritative
 // input. Neither a frame count, RID existence nor generation equality
 // alone satisfies this interface. No contact or hydraulic authority.
 template<class ExactInput>
 bool current(const ColliderEpoch &now,const ColliderPhysicsReceipt &p,ExactInput &&exact_input) const {
  if(stage_!=ColliderStage::Installed||!same_collider_epoch(epoch_,now)||
     !p.observed||!p.active||!p.sequence||p.sequence<=install_.physics_sequence||
     p.world!=install_.world||p.body!=install_.body||p.shape!=install_.shape||
     p.transform!=install_.transform||p.layer!=install_.layer||p.output!=install_.output)
   return false;
  return exact_input(key_,build_.input_witness,now);
 }
};

struct ColliderBlockBox { ColliderBlockKey lo{},hi{}; };
// Bounded coverage over the *entire* required mesh-block box. The engine
// adapter must compute this box from both the intended and actual swept
// sphere/recovery bounds and prove no active competing LOD. A missing block
// is not empty. The outer epoch is checked again after all block readbacks.
template<class ObserveBlock,class CurrentEpoch>
bool cover_lod0_box(const ColliderBlockBox &box,const ColliderEpoch &epoch,
                    bool exclusive_lod0,ObserveBlock &&observe,CurrentEpoch &&current){
 if(!exclusive_lod0||box.lo.lod!=0||box.hi.lod!=0||
    !same_collider_epoch(epoch,current()))return false;
 const int64_t nx=int64_t(box.hi.x)-box.lo.x+1;
 const int64_t ny=int64_t(box.hi.y)-box.lo.y+1;
 const int64_t nz=int64_t(box.hi.z)-box.lo.z+1;
 // No unlimited mesh enumeration; 125 is the existing 5^3 motion-region
 // bound, not an expansion of the hydraulic workspace.
 if(nx<=0||ny<=0||nz<=0||nx>5||ny>5||nz>5||nx*ny*nz>125)return false;
 for(int64_t z=box.lo.z;z<=box.hi.z;++z)
  for(int64_t x=box.lo.x;x<=box.hi.x;++x)
   for(int64_t y=box.lo.y;y<=box.hi.y;++y){
    if(!same_collider_epoch(epoch,current())||
       !observe(ColliderBlockKey{int32_t(x),int32_t(y),int32_t(z),0},epoch))
     return false;
   }
 return same_collider_epoch(epoch,current());
}
} // namespace geo7
