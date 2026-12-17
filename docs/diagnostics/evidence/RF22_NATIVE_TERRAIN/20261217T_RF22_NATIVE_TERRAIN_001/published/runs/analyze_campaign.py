from __future__ import annotations
import csv, gzip, hashlib, json, math, random, statistics, sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT=Path(__file__).resolve().parents[6]
RUN=Path(__file__).resolve().parent.parent
sys.path.insert(0,str(ROOT/'scripts/ci-opt2'))
import rf2_bench_monitor as policy

def sha(p):
 h=hashlib.sha256()
 with open(p,'rb') as f:
  for b in iter(lambda:f.read(1048576),b''):h.update(b)
 return h.hexdigest()

def read_json(p):return json.loads(Path(p).read_text(encoding='utf-8'))
def band(x):
 return '1-5L' if 1<=x<=5 else '6-19L' if x<20 else '20-99L' if x<100 else '100-249L' if x<250 else '250L+'

def summarize_arm(report):
 rows=report['timeline'];steps=[x['mechanisms']['step'] for x in rows]
 active=[len(x['parcels']) for x in rows];vol=Counter();ids=defaultdict(list);small=Counter();small_ticks=0;immobile=0;parcel_ticks=0
 for i,row in enumerate(rows):
  for p in row['parcels']:
   lit=int(p['litres']);vol[band(lit)]+=1;ids[str(p['id'])].append((i,float(row['simulated_seconds']),lit,p))
   parcel_ticks+=1
   if 1<=lit<=5:
    small_ticks+=1;small[str(p['id'])]+=1
    vel=p.get('velocity') or [0,0,0]
    if sum(float(v)**2 for v in vel)**.5<=.09:immobile+=1
 times={k:sum(float(s.get(k,0) or 0) for s in steps) for k in ('rpl3_step_ms','rpl3_motion_ms','rpl3_absorber_survey_ms','rpl3_absorber_prepare_ms','rpl3_absorber_parcels_ms','rpl3_intake_contact_ms','rpl3_interface_ms','rpl3_relay_ms','sdf_ms')}
 counts={k:sum(int(s.get(k,0) or 0) for s in steps) for k in ('sdf_queries','emitted_litres','absorbed_litres','rf22a_contact_sweep_trials','rf22a_contact_sweep_accepted','rf22b_floor_attempts','rf22b_floor_accepted','rpl3_coalesced','rpl3_subdivided','rpl3_dirty_basins','relay_attempts','relay_litres','g20_direct_transfer_litres','g21_physical_direct_transfer_litres','g21_interface_relay_litres')}
 dwell=[];censored_left=censored_right=0;small_spans=[]
 for pid,states in ids.items():
  span=max(0.0,states[-1][1]-states[0][1]);left=states[0][0]==0;right=states[-1][0]==len(rows)-1
  dwell.append({'id':pid,'span_s':span,'left_censored':left,'right_censored':right,'samples':len(states)})
  censored_left+=left;censored_right+=right
  seg=[];active_seg=[]
  for a,b in zip(states,[*states[1:],None]):
   is_small=1<=a[2]<=5
   if is_small:active_seg.append(a)
   if active_seg and (b is None or b[0]!=a[0]+1 or not 1<=b[2]<=5):
    small_spans.append(max(0.0,active_seg[-1][1]-active_seg[0][1]));active_seg=[]
 step_sum=times['rpl3_step_ms'];sim=float(report['final'].get('simulated_seconds') or rows[-1]['simulated_seconds'])
 basin_litres=int(report['final'].get('reservoir_litres',0));mobile=int(report['final'].get('parcel_litres',0));primary=int(report['final'].get('primary_litres',0))
 return {'status':report.get('status'),'reason':report.get('reason'),'ticks':len(rows),'simulated_seconds':sim,'edits':len(report.get('edits',[])),'accepted_edits':sum(e.get('result')=='accepted' for e in report.get('edits',[])),'revision':report.get('final',{}).get('revision'),'ledger_exact_all_ticks':all(bool(x.get('ledger_exact')) for x in rows) and bool(report['final'].get('ledger_exact')),'final_total_litres':primary+basin_litres+mobile,'primary_litres':primary,'stored_litres':basin_litres,'mobile_litres':mobile,'active_parcels':{'mean':statistics.fmean(active),'p95':float(sorted(active)[math.ceil(.95*len(active))-1]),'p99':float(sorted(active)[math.ceil(.99*len(active))-1]),'peak':max(active),'final':active[-1]},'parcel_ticks':parcel_ticks,'volume_sightings':dict(vol),'small_1_5L_parcel_ticks':small_ticks,'small_1_5L_unique_ids':len(small),'small_1_5L_ticks_per_id_mean':statistics.fmean(small.values()) if small else 0,'small_1_5L_immobile_ticks_le_0_09mps':immobile,'small_id_spans_s':{'median':statistics.median(small_spans) if small_spans else None,'p95':float(sorted(small_spans)[math.ceil(.95*len(small_spans))-1]) if small_spans else None,'max':max(small_spans) if small_spans else None,'left_censored':censored_left,'right_censored':censored_right,'lineage_or_birth_events_present':False},'id_observation_span_s':{'median':statistics.median(x['span_s'] for x in dwell),'p95':float(sorted(x['span_s'] for x in dwell)[math.ceil(.95*len(dwell))-1]),'max':max(x['span_s'] for x in dwell),'left_censored':censored_left,'right_censored':censored_right},'emitted_litres':counts['emitted_litres'],'absorbed_litres':counts['absorbed_litres'],'final_basins':len(report['final'].get('basins',[])),'rpl2_step_ms_total':step_sum,'rpl2_step_ms_per_sim_second':step_sum/sim if sim else None,'subsystem_ms':times,'subsystem_per_parcel_tick_ms':{k:(v/parcel_ticks if parcel_ticks else None) for k,v in times.items()},'sdf_queries':counts['sdf_queries'],'sdf_queries_per_parcel_tick':counts['sdf_queries']/parcel_ticks if parcel_ticks else None,'counts':counts,'physical_gates':report.get('physical_gates',{}),'geometry_preflight':report.get('geometry_preflight')}

def percentile(xs,p):
 if not xs:return None
 ys=sorted(xs);return ys[math.ceil(p*len(ys))-1]

def main():
 samples=[json.loads(x) for x in (RUN/'runs/host-samples.jsonl').read_text(encoding='utf-8').splitlines() if x.strip()]
 manifest=read_json(RUN/'manifest-95-frozen.json')
 campaign=[];arm_rows=[];ratios=[]
 for i in range(1,11):
  label=f'95p{i:02d}';order='RV' if i%2 else 'VR';pair=read_json(RUN/f'runs/{label}-pair.json');assert pair['order']==order and pair['round']==i
  arms={};arm_reports={}
  for arm in pair['arms']:
   v=arm['version'];receipt=read_json(RUN/f'runs/{label}/{label}-{v}-receipt.json');report=read_json(RUN/f'runs/{label}/{label}-{v}-report.json')
   assert receipt['module_loaded'] and receipt['module_sha_matches_project']
   expected=manifest['dll_sha256'][v];assert receipt['module_sha256']==expected
   # Reclassify the stored host samples from the bracketed timestamps.
   a=next(x for x in samples if x['utc']==receipt['timed_from']);z=next(x for x in samples if x['utc']==receipt['timed_through'])
   inside=[x for x in samples if receipt['timed_from']<=x['utc']<=receipt['timed_through'] and x not in (a,z)]
   decision=policy.classify(a,inside,z,receipt['monitor']['child_cpu_100ns'],receipt['pid'],None)
   summary=summarize_arm(report)
   arms[v]={'receipt':receipt,'decision_recomputed':decision,'metrics':summary};arm_reports[v]=report
   arm_rows.append({'round':i,'order':order,'arm':v,'monitor_eligible':decision['eligible'],'monitor_reasons':';'.join(decision['reasons']),'pid':receipt['pid'],'created_100ns':receipt['created_100ns'],'exit_code':receipt['exit_code'],'scenario_status':summary['status'],'ledger_exact':summary['ledger_exact_all_ticks'],'ticks':summary['ticks'],'simulated_seconds':summary['simulated_seconds'],'active_mean':summary['active_parcels']['mean'],'active_peak':summary['active_parcels']['peak'],'small_parcel_ticks':summary['small_1_5L_parcel_ticks'],'step_ms_per_sim_s':summary['rpl2_step_ms_per_sim_second'],'cpu_s':decision.get('child_cpu_100ns',0)/1e7,'external_cores':decision.get('external_mean_cores'),'working_set_peak_mib':None,'private_bytes_peak_mib':None})
  x,y=arms['R'],arms['V'];physical=all(x['metrics'][k]==y['metrics'][k] for k in ('ticks','simulated_seconds','edits','accepted_edits','revision','ledger_exact_all_ticks','geometry_preflight'))
  pair_ok=x['decision_recomputed']['eligible'] and y['decision_recomputed']['eligible'] and abs(x['decision_recomputed']['external_mean_cores']-y['decision_recomputed']['external_mean_cores'])<=policy.POLICY['max_pair_external_delta_cores']
  ratio=x['metrics']['rpl2_step_ms_per_sim_second']/y['metrics']['rpl2_step_ms_per_sim_second'] if False else y['metrics']['rpl2_step_ms_per_sim_second']/x['metrics']['rpl2_step_ms_per_sim_second']
  campaign.append({'round':i,'order':order,'pair_monitor_eligible':pair_ok,'physical_equivalence':physical,'ratio_V_over_R_step_ms_per_sim_s':ratio,'R':x['metrics'],'V':y['metrics'],'monitor':{'R':x['decision_recomputed'],'V':y['decision_recomputed']}})
  if pair_ok and physical:ratios.append({'round':i,'order':order,'ratio':ratio,'R':x['metrics']['rpl2_step_ms_per_sim_second'],'V':y['metrics']['rpl2_step_ms_per_sim_second']})
 arm_rows_path=RUN/'runs/campaign/arm-results.csv'
 with arm_rows_path.open('w',newline='',encoding='utf-8') as f:
  w=csv.DictWriter(f,fieldnames=list(arm_rows[0]));w.writeheader();w.writerows(arm_rows)
 values=[x['ratio'] for x in ratios];rv=[x['ratio'] for x in ratios if x['order']=='RV'];vr=[x['ratio'] for x in ratios if x['order']=='VR']
 ci=None
 if len(values)>=policy.POLICY['min_paired_rounds'] and min(len(rv),len(vr))>=policy.POLICY['min_each_order']:
  rng=random.Random(20261119);boot=[]
  for _ in range(10000):boot.append(statistics.median([rng.choice(rv) for __ in rv]+[rng.choice(vr) for __ in vr]))
  ci=[percentile(boot,.025),percentile(boot,.975)]
 summary={'schema':'rf22_native_95_campaign_analysis_v1','manifest_sha256':sha(RUN/'manifest-95-frozen.json'),'pairs':campaign,'performance':{'attempted_pairs':10,'eligible_pairs':[x['round'] for x in ratios],'n':len(values),'rv_n':len(rv),'vr_n':len(vr),'rejected_pairs':[x['round'] for x in campaign if not x['pair_monitor_eligible'] or not x['physical_equivalence']],'median_ratio_V_over_R':statistics.median(values) if values else None,'mad_ratio':statistics.median(abs(v-statistics.median(values)) for v in values) if values else None,'rv_median':statistics.median(rv) if rv else None,'vr_median':statistics.median(vr) if vr else None,'bootstrap_95_ci_stratified_order_seed_20261119_n_10000':ci,'adequate_by_monitor_policy':len(values)>=policy.POLICY['min_paired_rounds'] and min(len(rv),len(vr))>=policy.POLICY['min_each_order'],'performance_qualified':False,'qualification_reason':'The integrated 95-edit scenario failed RF22B producer/consumer reachability; performance is descriptive and cannot be reported as overall RF2.2 benefit.'},'policy':policy.POLICY,'memory_process_private_bytes':'NOT_MEASURED_BY_THIS_MONITOR','memory_host':{'load_pct_peak':max(x['decision_recomputed'].get('peak_memory_load_pct',0) for x in (c['R'] for c in [])) if False else None},'all_pilot_receipts_reused':False}
 (RUN/'runs/campaign/analysis.json').write_text(json.dumps(summary,indent=2,sort_keys=True)+'\n',encoding='utf-8')
 print(json.dumps(summary['performance'],sort_keys=True));print('analysis',RUN/'runs/campaign/analysis.json')

if __name__=='__main__':main()
