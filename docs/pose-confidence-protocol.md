# Can missing craters tell us when not to trust a pose?

The combined navigation method already produces an estimate. Although
including missing craters did not consistently improve that estimate, it
might still tell us whether the estimate is unreliable. This retrospective
diagnostic tests that different question. We have already inspected overall
pose success in both studies, but have not inspected these acceptance
comparisons. It is exploratory, not an independent validation or a deployed
confidence model.

## Fixed comparisons

Use the recorded `gated_positive` estimate in all cases from the
[visibility study](visibility-aware-fusion-results.md) (24 poses) and
[March transfer study](second-geographic-visibility-results.md) (16 poses).
Never reselect a pose using ground truth or any of the confidence metrics.
Group results by study, pipeline, and image condition (18 groups); each
group contains the same 16 or 24 poses scored under identical conditions.
These are paired observations across conditions/pipelines, not independent
new images.

For the selected pose, rank estimates by six fixed scores (higher is
better):

- Image score: the agreement of image textures at the selected pose.
- Matched count: number of matched craters.
- Detected-only score: evidence from matching detected craters.
- Detected + missing score: adds penalties for unmatched expected craters.
- Shared-reliability score: allows camera reliability to be uncertain.
- Missing-only term: detected + missing minus detected-only score. It
  deliberately ignores the detected evidence and is a diagnostic, not a
  calibrated confidence value. No expected landmarks can produce zero
  penalty, which may misleadingly look good.

Accept the top 50%, 75%, and 100% of the estimates separately in each group;
ties break by tile name, pass direction, then trial index in ascending
order. Do not use true pose, error, trial success, or detector-training labels
to choose estimates. The counts of wrong accepted, correct accepted,
wrong refused, and correct refused will be reported for every comparison.
Report per-group counts and aggregates by pipeline and condition;
keep the baseline comparison at identical acceptance counts. Thresholds
are computed from the batch scores, so this is an offline ranking
comparison, not a validated absolute threshold for flight use.

Primary comparison: at 75% acceptance, compare detected + missing versus
detected-only on the adapted pipeline across both studies and all three
conditions, summing the rejected/accepted counts descriptively. Report
separate clean, noisy, and blocked counts and geographic breakdowns; even if
the sum improves, inconsistent effects must be reported. Report all six
metrics and both other acceptance levels, regardless of result.

If a confidence metric appears promising, any further validation requires
a new protocol and new pose seed, with thresholds chosen solely from these
earlier experiments. No tuning or metric cherry-picking in this diagnostic.
