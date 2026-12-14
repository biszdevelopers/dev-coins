# Database performance

Both backends run from the same binary and the same schema. The numbers below
compare them on one machine with the same seeded database and the same client.

## Method

- Release build (`-DCMAKE_BUILD_TYPE=Release`, Drogon built with PostgreSQL and
  SQLite), Windows 11, MSYS2 UCRT64, local NVMe.
- PostgreSQL 18 on a project-local cluster; SQLite 3.53.4 with WAL and
  `synchronous=FULL`. SQLite reader connections are configured with a 64 MB
  page cache, 256 MB mmap, and in-memory temp store.
- `scripts/bench.py`: closed-loop workers, authenticated sessions, 1 DC
  transfers alternating between two funded members, and wallet reads.
- `DCMS_DISABLE_RATE_LIMIT=1` so the measurement reflects the database, not the
  per-IP budget.
- Warm processes, no other load. Percentiles are per request.

Reproduce:

```bash
python scripts/bench.py --base-url http://127.0.0.1:8080 --scenario mixed \
  --requests 600 --concurrency 8
```

## Results

Concurrency 8, 600 requests per phase:

| Phase | Engine | Throughput | p50 | p95 | p99 | Errors |
|---|---|---:|---:|---:|---:|---:|
| Read | SQLite | 1808 rps | 2.79 ms | 8.45 ms | 25.41 ms | 0 |
| Read | PostgreSQL | 1294 rps | 3.96 ms | 18.60 ms | 28.22 ms | 0 |
| Write | SQLite | 380 rps | 18.11 ms | 34.34 ms | 74.94 ms | 0 |
| Write | PostgreSQL | 228 rps | 27.81 ms | 69.69 ms | 121.14 ms | 0 |

Concurrency 32, 2400 read requests and 1200 mixed requests:

| Phase | Engine | Throughput | p50 | p95 | p99 | Errors |
|---|---|---:|---:|---:|---:|---:|
| Read | SQLite | 1969 rps | 11.89 ms | 20.36 ms | 36.78 ms | 0 |
| Read | PostgreSQL | 2032 rps | 9.31 ms | 15.84 ms | 33.50 ms | 0 |
| Write | SQLite | 387 rps | 50.97 ms | 166.11 ms | 282.60 ms | 0 |
| Write | PostgreSQL | 218 rps | 92.12 ms | 321.59 ms | 484.80 ms | 0 |

## Interpretation

SQLite reaches 97% of PostgreSQL read throughput at 32 concurrent clients (and
exceeds it at 8), while write throughput is 1.7 times PostgreSQL at both tested
levels. The single writer avoids lock contention and the WAL reader pool keeps
reads parallel; configuring the reader cache closed the high-concurrency read
gap (p99 fell from 418 ms to 37 ms). PostgreSQL remains the right choice for
multiple writer processes, long analytical write transactions, or a database on
a separate host.

These numbers are a measured baseline, not a universal guarantee. Re-run the
benchmark on the deployment hardware before changing engines.

`DCMS_SQLITE_SYNCHRONOUS=NORMAL` is faster still but can lose the last
transactions on power loss. `FULL` was used for all numbers above, so parity
does not depend on weakening durability.
