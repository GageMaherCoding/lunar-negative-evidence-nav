import unittest
from calibrated_confidence import fit, metrics, sigmoid


class ConfidenceModelTest(unittest.TestCase):
    def test_fit_uses_observable_features_not_label(self):
        rows=[{"x":x,"constant":10,"joint_success":int(x>0)} for x in range(-5,6)]
        model=fit(rows,("x","constant"))
        self.assertLess(model.predict({"x":-5,"constant":10}),.5)
        self.assertGreater(model.predict({"x":5,"constant":10}),.5)
        self.assertEqual(model.scales[1],1)
        self.assertEqual(model.weights[2],0)
        a={"x":2,"constant":10,"joint_success":1}
        b={**a,"joint_success":0}
        self.assertEqual(model.predict(a),model.predict(b))
        self.assertLess(metrics(rows,model)["brier"],.25)

    def test_stable_probabilities_and_invalid_training(self):
        self.assertEqual(sigmoid(-1000),0)
        self.assertEqual(sigmoid(1000),1)
        with self.assertRaises(ValueError):
            fit([{"x":1,"joint_success":1}],("x",))


if __name__=="__main__":
    unittest.main()
