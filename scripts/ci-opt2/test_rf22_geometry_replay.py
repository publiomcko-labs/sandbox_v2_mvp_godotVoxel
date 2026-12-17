"""Contract tests for the RF22 offline lattice extractor."""
import unittest
from rf22_geometry_replay import extract, interpolate


def trace():
    return [
        "1|0|H|rfc123-v1\n",
        "2|1|RF22_GEOMETRY|SWEEP|7|3|10|20|30|2|2|2|0|1|2|3|4|5|6|7\n",
        "3|1|W|RF22_GEOMETRY_REF|2|SWEEP|7|3|P,W,42\n",
        "4|2|W|RF22_GEOMETRY_REF|2|SWEEP|7|3|P,W,43\n",
        "5|2|F|COMPLETE|0|0|0\n",
    ]


class GeometryReplayTests(unittest.TestCase):
    def test_exact_values_and_shared_reference(self):
        result = extract(trace())
        self.assertEqual(result["lattices"][2]["sdf"], list(range(8)))
        self.assertEqual([r["capture"] for r in result["references"]], [2,2])
        self.assertEqual(interpolate(result["lattices"][2], [10.5,20.5,30.5]), 3.5)

    def test_axis_order(self):
        lattice = extract(trace())["lattices"][2]
        for point, expected in [([10.5,20,30],.5),([10,20.5,30],1),
                                ([10,20,30.5],2)]:
            self.assertEqual(interpolate(lattice,point),expected)

    def test_outside(self):
        with self.assertRaises(ValueError):
            interpolate(extract(trace())["lattices"][2], [9,20,30])

    def test_missing_footer(self):
        with self.assertRaises(ValueError):
            extract(trace()[:-1])

    def test_incomplete_footer(self):
        rows = trace()
        rows[-1] = rows[-1].replace("COMPLETE","INCOMPLETE")
        with self.assertRaises(ValueError):
            extract(rows)

    def test_dangling_reference(self):
        rows = trace()
        rows[2] = rows[2].replace("REF|2|","REF|9|")
        with self.assertRaises(ValueError):
            extract(rows)

    def test_revision_mismatch(self):
        rows = trace()
        rows[2] = rows[2].replace("SWEEP|7|","SWEEP|8|")
        with self.assertRaises(ValueError):
            extract(rows)

    def test_truncated_lattice(self):
        rows = trace()
        rows[1] = rows[1].replace("|6|7\n","|6\n")
        with self.assertRaises(ValueError):
            extract(rows)

    def test_nonfinite(self):
        rows = trace()
        rows[1] = rows[1].replace("|6|7\n","|6|nan\n")
        with self.assertRaises(ValueError):
            extract(rows)

    def test_sequence_gap(self):
        rows = trace()
        rows[3] = rows[3].replace("4|2|","8|2|",1)
        with self.assertRaises(ValueError):
            extract(rows)


if __name__ == "__main__":
    unittest.main()
