import copy
import unittest
from g21_rev7_congestion import audit

def fixture():
    p = [{"id": i, "litres": 100, "source_opening": "a", "material": "hydro:water"}
         for i in range(20)]
    p.append(dict(id=20, litres=100, source_opening="b", material="hydro:water"))
    f = dict(revision=7, ledger_exact=True, source_litres=1000,
             reservoir_litres=1900, parcel_litres=2100, parcels=p[:16])
    o = dict(revision=7, ledger_exact=True, primary_litres=1000,
             reservoir_litres=1900, parcel_litres=2100, initial_litres=4000,
             injected_litres=0, primary_owner="A", parcels=p,
             openings=[dict(id="a", source="A"), dict(id="b", source="B")])
    m = dict(final=f, reconstruction_sim_ticks=5220, replayed_edit_count=7,
             final_inventory=dict(count=21, primary_litres=2000, secondary_litres=100, total_litres=2100),
             final_capture=dict(revision=7,ticks=5220,mobile_litres=2100),
             reconstruction_samples=[dict(simulated_after_edit_s=240.0, parcel_litres=1800,
                 secondary_mobile_litres=100, primary_mobile_litres=1700,
                 primary_litres=3100, inventory_litres=1800, inventory_count=18, moving=18)])
    return m, dict(schema="sandbox_rpl2_f9_v1", runtime_source_sha="exact", revision=7, owners=o)

class TestAudit(unittest.TestCase):
    def test_truncated_summary_cannot_false_pass(self):
        m,f=fixture()
        result=audit(m,f,"exact")
        self.assertEqual(result["primary_mobile_litres"],2000)
        self.assertEqual(result["late_primary_backlog_growth"],300)
        self.assertEqual(result["status"],"FAIL_CONGESTION")
        f["owners"]["parcels"]=f["owners"]["parcels"][:16]
        with self.assertRaisesRegex(ValueError,"incomplete"):
            audit(m,f,"exact")
    def test_missing_duplicate_and_wrong_balance(self):
        m,f=fixture()
        for change in ("duplicate","mass","sample","identity","capture"):
            mm,ff=copy.deepcopy((m,f))
            if change=="duplicate": ff["owners"]["parcels"][1]["id"]=0
            if change=="mass": ff["owners"]["initial_litres"]+=1
            if change=="sample": mm["reconstruction_samples"][0]["primary_mobile_litres"]-=1
            if change=="identity": ff["runtime_source_sha"]="other"
            if change=="capture": mm["final_capture"]["revision"]=1
            with self.assertRaises(ValueError):
                audit(mm,ff,"exact")
    def test_valid_inventory_can_pass(self):
        m,f=fixture()
        m["reconstruction_samples"][0].update(parcel_litres=2100,primary_mobile_litres=2000,
                                              inventory_litres=2100,inventory_count=21,moving=21)
        self.assertEqual(audit(m,f,"exact")["status"],"PASS")

if __name__=="__main__":
    unittest.main()
