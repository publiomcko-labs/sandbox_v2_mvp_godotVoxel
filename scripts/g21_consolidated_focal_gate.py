#!/usr/bin/env python3
"""Receipt gate; does not promote the historical geographic FAIL or human acceptance."""
import argparse
import json
from pathlib import Path
import tempfile
import zipfile
from g21_residual_audit import audit

def main():
    p=argparse.ArgumentParser()
    p.add_argument('evidence',type=Path)
    p.add_argument('manifest',type=Path)
    p.add_argument('--runtime',required=True)
    p.add_argument('--kind',choices=['original','complement'],required=True)
    p.add_argument('--out',type=Path,required=True)
    args=p.parse_args()
    pin=json.loads(args.manifest.read_text(encoding='utf-8-sig'))
    assert pin['source_sha']==args.runtime
    names=[f'g21-relay-focal-candidate-{scale}x' for scale in [1,10]]
    if args.kind=='complement':
        names += [f'g21-relay-rev7-closure-candidate-{scale}x' for scale in [1,10]]
    records=[]
    errors=[]
    for name in names:
        path=args.evidence/name
        try:
            files=list(path.rglob('metadata.json'))
            assert len(files)==1, 'single metadata required'
            m=json.loads(files[0].read_text(encoding='utf-8-sig'))
            f9=list(path.rglob('rpl2-*.json'))
            assert len(f9)==1, 'single original F9 required'
            f=json.loads(f9[0].read_text(encoding='utf-8-sig'))
            with tempfile.TemporaryDirectory() as td:
                zpath=Path(td)/'local-pack.zip'
                with zipfile.ZipFile(zpath,'w') as z:
                    z.write(files[0],'metadata.json')
                    z.write(f9[0],f9[0].name)
                a=audit(zpath,60)
            a.pop('zip_sha256',None) # repacking is not the remote artifact identity
            checks={
                'identity': a['runtime']==args.runtime and a['native_sha256'].upper()==pin['dll_sha256'].upper() and a['engine_sha256'].upper()==pin['godot_sha256'].upper(),
                'ledger': a['ledger_exact'] and a['mass_difference']==0 and a['all_sample_ledgers_exact'],
                'full_horizons': a['feed_s']>=239.99 and a['drain_s']>=239.99,
                'closure': a['source_closed'] and all(c['before']['sdf']>0 and c['after']['sdf']<0 for c in a['closure_sdf']) and bool(a['closure_sdf']),
                'dry_cave': all(m['g21_cave'].get(k,False) for k in ('dry','known_air','rock_shell')),
                'zero_residual': a['residual_litres']==0 and a['tail_mobile_range']==[0,0],
                'idle': a['tail_sample_span_s']>=58 and a['tail_sampled_sdf_nonzero']==0 and a['tail_relay_samples']==0,
                'certificates': not a['inconsistent_certificates'] and not any(b['g20_cut'].get('structural_limit',False) for b in f['owners']['basins']),
                'mouths': bool(a['receipt_balances']) and all(b['difference']==0 and b['internal_return']==0 and (b['relay']==0 or (b['matched_exterior_drops'] and b['first_seen'])) for b in a['receipt_balances']),
                'relay': sum(b['relay'] for b in a['receipt_balances'])>0,
                'captures': all(len(list(path.rglob(k+'.png')))==1 for k in ('g21-saturated-F10','g21-saturated-surface','g21-drained-surface'))
            }
            if 'closure' in name:
                checks['independent_complement']=m['status']=='PASS' and m['g21_dormant'] and m['g21_relay_at_sill'] and m['g21_feed_sustained']
            else:
                checks['geography_preserved']=m['status']=='PASS' or (m['status']=='FAIL' and m['reason']=='G21_RELAY_PHYSICAL_GATE_NOT_PROVEN' and not m['g21_selected'] and not m['g21_feed_final']['b'])
            records.append({'artifact':name,'checks':checks,'audit':a})
            errors.extend(f'{name}: {k}' for k,v in checks.items() if not v)
        except Exception as e:
            errors.append(f'{name}: {e}')
    args.out.write_text(json.dumps({'runtime':args.runtime,'evidence':records,'errors':errors,'note':'Receipt prerequisites only; visual and material review, historical geographic FAIL and human acceptance unchanged.'},indent=2,allow_nan=False))
    if errors:
        raise SystemExit('\n'.join(errors))
    print('G21_CONSOLIDATED_RECEIPTS_PASS', args.kind)

if __name__=='__main__':
    main()
