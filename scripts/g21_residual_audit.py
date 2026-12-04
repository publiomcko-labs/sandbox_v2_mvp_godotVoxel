#!/usr/bin/env python3
"""Read-only G21 relay focal evidence diagnostics, not a replacement gate."""
import argparse
import collections
import hashlib
import json
import math
from pathlib import Path
import zipfile


def xyz(value):
    return tuple(float(v) for v in value.strip('()').split(','))


def audit(path, tail_seconds):
    with zipfile.ZipFile(path) as z:
        meta_names = [n for n in z.namelist() if n.endswith('/metadata.json') or n == 'metadata.json']
        f9_names = [n for n in z.namelist() if Path(n).name.startswith('rpl2-') and n.endswith('.json')]
        if len(meta_names) != 1 or len(f9_names) != 1:
            raise ValueError('expected exactly one focal metadata and F9 snapshot')
        m, f = (json.loads(z.read(n)) for n in (meta_names[0], f9_names[0]))
    o = f['owners']
    basins = o['basins']
    parcels = o['parcels']
    incoming = collections.Counter()
    moving = collections.Counter()
    for b in basins:
        incoming.update(b['received_from_outlet_litres'])
    for p in parcels:
        moving[p['source_opening']] += p['litres']
    receipts = []
    for mouth in o['openings']:
        transported = sum(mouth[k] for k in ('emitted_litres', 'relay_litres', 'topology_remap_litres'))
        if not transported:
            continue
        mid = mouth['id']
        certs = []
        for cert in m.get('g21_route_certificates', {}).values():
            if cert['id'] != mouth['source'] or cert['revision'] != mouth['revision']:
                continue
            for c in cert['sill_candidates']:
                if (c['accepted'] and c['minimum_birth_certified'] and c['flow_area_m2'] > 0
                        and c['flow_width_m'] > 0 and c['external_drop_m'] > 0
                        and math.isclose(c['sill_m'], mouth['sill_m'], abs_tol=1e-6)
                        and math.isclose(c['flow_y_m'], mouth['physical_mouth_y'], abs_tol=1e-6)):
                    certs.append(c['external_drop_m'])
        receipts.append(dict(id=mid, source=mouth['source'], revision=mouth['revision'],
                             transported=transported, received=incoming[mid], mobile=moving[mid],
                             difference=transported-incoming[mid]-moving[mid], relay=mouth['relay_litres'],
                             matched_exterior_drops=sorted(set(certs)), first_seen=mid in m.get('g21_route_first_seen', {}),
                             internal_return=mouth['r14_uncrossed_internal_litres']))
    residual = []
    for p in parcels:
        x, _, z = xyz(p['position'])
        nearest = []
        for b in basins:
            bx, _, bz = xyz(b['center'])
            nearest.append((math.hypot(x-bx, z-bz), b))
        nearest.sort(key=lambda pair: pair[0])
        residual.append(dict(parcel=p, nearest_xz=[dict(distance_m=d, id=b['id'],
                        litres=b['litres'], retention=b['relay_retention_litres'], capacity=b['capacity_litres'],
                        diagnostic_capacity=b['g20_cut']['capacity_litres'], state=b['r14_certification_state'],
                        outlet_count=b['outlet_count']) for d, b in nearest[:3]]))
    samples = [s for s in m['g21_samples'] if s['phase'] == 'drain']
    tail = [s for s in samples if s['sim_s'] >= samples[-1]['sim_s']-tail_seconds] if samples else []
    return dict(zip_sha256=hashlib.sha256(path.read_bytes()).hexdigest(), runtime=f['runtime_source_sha'],
                native_sha256=f['native_sha256'], engine_sha256=f['engine_sha256'], revision=f['revision'],
                geographic_status=m['status'], geographic_reason=m['reason'], feed_s=m['g21_feed_sim_s'],
                drain_s=m['g21_drain_sim_s'], source_closed=m['g21_source_closed'], closure_sdf=m['g21_closure_sdf'],
                ledger_exact=o['ledger_exact'], mass_difference=o['initial_litres']+o['injected_litres']-o['reservoir_litres']-o['parcel_litres'],
                all_sample_ledgers_exact=all(s['ledger_exact'] and s['mass_balance_litres']==0 for s in m['g21_samples']),
                residual_litres=o['parcel_litres'], residual=residual, receipt_balances=receipts,
                inconsistent_certificates=[b['id'] for b in basins if b['r14_certification_state']=='SPILL_CERTIFIED' and not b['outlet_count']],
                survey_reasons=o['survey_reasons'], tail_sample_count=len(tail),
                tail_sample_span_s=tail[-1]['sim_s']-tail[0]['sim_s'] if tail else None,
                tail_sampled_sdf_nonzero=sum(s['sdf_queries']>0 for s in tail),
                tail_sampled_sdf_sum=sum(s['sdf_queries'] for s in tail),
                tail_mobile_range=[min(s['mobile_litres'] for s in tail),max(s['mobile_litres'] for s in tail)] if tail else None,
                tail_relay_samples=sum(s['relay_count_tick']>0 for s in tail),
                note='XZ nearest is not contact proof; sampled SDF is not cumulative work; no automatic PASS or trajectory reconstruction')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('zip', type=Path)
    parser.add_argument('--tail-seconds', type=float, default=60)
    args = parser.parse_args()
    print(json.dumps(audit(args.zip, args.tail_seconds), indent=2, allow_nan=False))
