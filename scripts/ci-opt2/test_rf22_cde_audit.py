import unittest
from rf22_cde_audit import audit

def rows(events):
    return [f"{i}|1|{k}|{b}\n" for i,(k,b) in enumerate(events+[("F","COMPLETE")],1)]

class CDETests(unittest.TestCase):
    def test_admission(self):
        event="RF22C_ADMISSION|owner|7|10|3|2|1|5|7|0.1|0.2|10|P,W,42,water,3"
        self.assertTrue(audit(rows([("W",event)]))["coverage"]["C"])
        with self.assertRaises(ValueError):
            audit(rows([("W",event.replace("|5|7|","|5|8|"))]))
    def test_region(self):
        selected=("E","RF22D_SELECTED|1|2|3|4|7|1|1")
        entered=("W","RF22D_SURVEY_ENTER|1|7|2|3|4|P,W,42,water,3")
        self.assertTrue(audit(rows([selected,entered]))["coverage"]["D"])
        with self.assertRaises(ValueError): audit(rows([entered]))
    def test_capacity(self):
        event="RF22D_CAPACITY|1|7|R,B,a,water,5,7,0,1,10|R,A,a,water,5,7,0,0.9,20"
        audit(rows([("E",event)]))
        with self.assertRaises(ValueError):
            audit(rows([("E",event.replace("R,A,a,water,5","R,A,a,water,6"))]))
    def test_transfer(self):
        event="RF22E_TRANSFER|1|7|a|b|5|2|1|3|0.2"
        audit(rows([("E",event)]))
        with self.assertRaises(ValueError):
            audit(rows([("E",event.replace("|2|1|3|","|2|1|4|"))]))
    def test_missing_footer(self):
        with self.assertRaises(ValueError): audit([])
    def test_empty_coverage(self):
        self.assertEqual(audit(rows([]))["coverage"],dict(C=False,D=False,E=False))

if __name__=="__main__":
    unittest.main()
