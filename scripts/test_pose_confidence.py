import unittest
from pose_confidence import acceptance, summarize_group, aggregate


def row(trial, success, score):
    return dict(pair="tile", query_side="a", trial=trial,
                joint_success=success, positive_score=score,
                all_score=score - 2, latent_score=score,
                image_score=score, matched=score)


class ConfidenceTest(unittest.TestCase):
    def test_ties_do_not_favor_success(self):
        rows = [row(3,1,5), row(1,0,5), row(2,1,5), row(0,0,5)]
        result = acceptance(rows,"positive",50)
        self.assertEqual(result, dict(correct_accepted=0, wrong_accepted=2,
            correct_refused=2, wrong_refused=0))
        self.assertEqual(acceptance(list(reversed(rows)),"positive",50), result)

    def test_full_acceptance_and_aggregate(self):
        rows = [row(i,i%2,i) for i in range(4)]
        report = summarize_group(rows)
        for counts in report["100"].values():
            self.assertEqual(counts, dict(correct_accepted=2, wrong_accepted=2,
                correct_refused=0, wrong_refused=0))
        pooled = aggregate([report,report])
        self.assertEqual(pooled["75"]["positive"], {k:v*2 for k,v in report["75"]["positive"].items()})

    def test_invalid_inputs(self):
        with self.assertRaises(ValueError):
            acceptance([row(0,0,0)]*4,"positive",50)
        with self.assertRaises(ValueError):
            acceptance([row(0,0,0)],"positive",75)


if __name__ == "__main__":
    unittest.main()
