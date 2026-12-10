# Software verification records

A bounty submission can carry a structured verification record so manual tests,
checklists, reports, source inspection, benchmarks, reproducibility, and
isolated-execution status are not left in an unstructured comment.

## Fields

| Field | Purpose |
|---|---|
| Manual test record | What was run by hand and the observed result |
| Acceptance checklist | Which acceptance criteria were checked |
| Report evidence | An evidence item attached to the submission |
| Source inspection | What the reviewer read and whether the change stays in scope |
| Benchmark evidence | Measured performance or resource evidence |
| Reproducibility record | Seed, command, environment, and repeated result |
| Isolated execution | The isolated runner used, or an explicit manual-only statement |

The assigned bounty reviewer or an administrator records the record. The
participant can read it. Evidence references must belong to the organization and
must not be deleted.

## Execution safety

Uploaded executables and source are never run inside the DCMS server process.
When no isolated execution facility is available, the record must say
`manual only`; the workflow does not fabricate an automatic test result.

## API

| Method | Path | Purpose |
|---|---|---|
| GET | `/bounties/submissions/{id}/verification` | Read the record, or null |
| PUT | `/bounties/submissions/{id}/verification` | Save the record (assigned reviewer/`ADMIN`) |

## Limits

The record is evidence, not an automatic pass. It does not execute source or
binaries, and it does not replace the defence or the bounty review.
