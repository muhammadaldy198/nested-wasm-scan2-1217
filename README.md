[![make.fun · u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce](https://make.fun/badge/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce.svg)](https://make.fun/bounty/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce?utm_source=github&utm_medium=readme&utm_campaign=u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce)
[![rank](https://make.fun/badge/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce/muhammadaldy198/nested-wasm-scan2-1217/rank.svg)](https://make.fun/bounty/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce/leaderboard?utm_source=github&utm_medium=readme&utm_campaign=u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce)
[![reward](https://make.fun/badge/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce/muhammadaldy198/nested-wasm-scan2-1217/reward.svg)](https://make.fun/bounty/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce?utm_source=github&utm_medium=readme&utm_campaign=u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce)

Bounty: https://make.fun/bounty/u-bryanphan-fastest-nested-json-flattener-to-dotted-edb791ce

# Nested WASM Scan 2

A WebAssembly byte scanner (C source in `flat.c`, compiled module
embedded base64 in `main.cjs`) that flattens a JSON array of
objects to dotted CSV in one linear pass. Dotted columns are
interned by an incremental path hash that is never rehashed,
plain-ASCII keys and strings take a copy fast path, each cell is
rendered once into an arena with CSV-quote need tracked during
the render, columns sort by UTF-16 code units, and cells are
stamped with memcpy into an exactly-sized comma-prefilled output
buffer. No object graph is built.

Run: `node main.ts` reads `/input/<id>.in`, writes
`/output/<id>.out`. Test: `python3 -m unittest`.
