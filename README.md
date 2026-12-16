[![make.fun · u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce](https://make.fun/badge/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce.svg)](https://make.fun/bounty/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce?utm_source=github&utm_medium=readme&utm_campaign=u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce)
[![rank](https://make.fun/badge/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce/muhammadaldy198/nested-wasm-scan2-1217/rank.svg)](https://make.fun/bounty/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce/leaderboard?utm_source=github&utm_medium=readme&utm_campaign=u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce)
[![reward](https://make.fun/badge/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce/muhammadaldy198/nested-wasm-scan2-1217/reward.svg)](https://make.fun/bounty/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce?utm_source=github&utm_medium=readme&utm_campaign=u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce)

Bounty: https://make.fun/bounty/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce

# Nested Source Scan

A pure-source linear scanner in `main.ts` (no WASM, no embedded
blob) that flattens a JSON array of objects to dotted CSV in one
pass. Dotted paths are interned by (parent path, key) so leaves
reuse column ids without rehashing full paths, plain strings are
sliced without decoding, array cells compact through stringify,
columns sort by UTF-16 code units, and cells stamp into
sorted-column rows. No object graph is built for the rows.

Run: `node main.ts` reads `/input/<id>.in`, writes
`/output/<id>.out`. Test: `python3 -m unittest`.
