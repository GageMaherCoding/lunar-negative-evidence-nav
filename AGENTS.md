# Project verification rules

- Keep the score function pure; it must not read files, invoke rendering or
  own experiment state. Keep simulation and display outside the scoring core.
- Model probabilities are validated by construction. Do not silently clamp
  invalid inputs or swallow failed checks.
- Prefer small concrete functions and standard-library types. Add dependencies
  only for a demonstrated experimental need; avoid speculative frameworks.
- For every behavior change, add a deterministic regression test and run
  `make check`. Report failed tests and limitations; do not claim success from
  code inspection alone. Convert repeated mistakes to enforceable checks.
- Freeze evaluation seeds, geographic splits, thresholds and comparator
  definitions before evaluating external data. Never call synthetic results
  lunar performance. Record negative and stress-condition results.
