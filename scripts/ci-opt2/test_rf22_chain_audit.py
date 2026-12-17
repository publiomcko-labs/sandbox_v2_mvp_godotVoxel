"""Synthetic structural contracts; no Native qualification."""
import unittest
from rf22_chain_audit import audit


def rows(events):
    return [f"{i}|1|{kind}|{body}\n" for i,(kind,body) in enumerate(events,1)]


def fixture():
    p="P,W,42,water,2"
    return [("W",f"RF22A_BEGIN|1|1|7|{p}"),
            ("W",f"RF22A_NATIVE_BEGIN|1|7|{p}"),
            ("RF22_GEOMETRY","SWEEP|7|3|0|0|0|2|2|2|1|1|1|1|1|1|1|1"),
            ("W",f"RF22_GEOMETRY_ATTEMPT|1|3|SWEEP|7|3|{p}"),
            ("W",f"RF22A_NATIVE_PROOF|1|7|{p}"),
            ("W",f"RF22A_TRIAL|1|1|7|{p}"),
            ("E","SPLIT|P,B,42,water,2|P,A,42,water,1|P,A,43,water,1"),
            ("E","MERGE|P,B,42,water,1|P,B,43,water,1|P,A,42,water,2"),
            ("F","COMPLETE")]


class ChainTests(unittest.TestCase):
    def test_valid(self):
        result=audit(rows(fixture()))
        self.assertEqual(len(result["attempts"]),1)
        self.assertEqual(len(result["lineage"]),2)

    def test_missing_result(self):
        f=fixture()
        del f[4]
        with self.assertRaises(ValueError): audit(rows(f))

    def test_wrong_capture(self):
        f=fixture()
        f[3]=("W",f[3][1].replace("|1|3|","|1|99|"))
        with self.assertRaises(ValueError): audit(rows(f))

    def test_wrong_parcel(self):
        f=fixture()
        f[5]=("W",f[5][1].replace("P,W,42","P,W,43"))
        with self.assertRaises(ValueError): audit(rows(f))

    def test_mass(self):
        f=fixture()
        f[6]=("E",f[6][1].replace("43,water,1","43,water,2"))
        with self.assertRaises(ValueError): audit(rows(f))

    def test_missing_footer(self):
        with self.assertRaises(ValueError): audit(rows(fixture()[:-1]))

    def test_b(self):
        p="P,W,42,water,2"
        names=("RF22B_BEGIN","RF22B_NATIVE_BEGIN","RF22B_NATIVE_END",
               "RF22B_SERVICE","RF22B_RETENTION_FINAL")
        result=audit(rows([("W",f"{n}|1|7|{p}") for n in names]+[("F","COMPLETE")]))
        self.assertEqual(result["attempts"][1]["family"],"B")


if __name__=="__main__":
    unittest.main()
