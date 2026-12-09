# Evidence

Evidence is stored outside PostgreSQL and described by metadata inside it. A
file is uploaded in chunks, assembled on the server, hashed with SHA-256, and
stored once under `runtime-data/objects/`. Duplicate bytes share the stored
object, but every upload keeps its own filename, uploader, visibility, and
association.

## Storage layout

```
runtime-data/
├── objects/            content-addressed original bytes
├── temporary-uploads/  in-progress chunk sets
└── quarantine/         reserved for isolated holding
```

Set `DCMS_EVIDENCE_ROOT` to move the store. The directory must be writable by
the server and must not be inside a publicly served directory. `runtime-data/`
is ignored by Git.

## Uploads

1. `POST /evidence/uploads` declares the filename, content type, category,
   visibility, association, size, and chunk size. The server checks the member
   and organization quotas and free disk space.
2. `PUT /evidence/uploads/{id}/chunks` sends one chunk. The chunk index travels
   in `X-DCMS-Chunk-Index`; the body is `application/octet-stream`. Chunks can
   be retried safely.
3. `POST /evidence/uploads/{id}/complete` checks every chunk, assembles the
   file, verifies the declared size, computes SHA-256, stores the object, and
   creates the evidence record.
4. `DELETE /evidence/uploads/{id}` cancels an in-progress upload.

Initial limits are 20 MB per file, 500 MB per member, 5 GB per organization, and
512 MB of free-space reserve. `DCMS_EVIDENCE_MAX_BYTES` can lower or raise the
per-file limit up to 100 MB. Chunk bodies remain under the global 1 MB request
limit.

## Content types

Allowed types include PDF, ZIP, JSON, plain text, Markdown, CSV, PNG, JPEG,
GIF, WebP, MP4, WebM, MP3, OGG, WAV, tar, gzip, and
`application/octet-stream`. Executables and script types are not accepted as
content types. Filenames with path separators or `..` are rejected.

## Quarantine and review

New evidence starts `QUARANTINED` with `scan_status = NOT_SCANNED`. The server
does not claim to have scanned a file when no scanner is configured. While
quarantined, only the uploader, an administrator, or an auditor can download it.

An administrator or auditor reviews the record with
`POST /evidence/{id}/review`:

| Status | Meaning |
|---|---|
| VERIFIED | Usable evidence |
| INSUFFICIENT | Not enough proof |
| IRRELEVANT | Does not address the requirement |
| DISPUTED | Authenticity or meaning is contested |
| REJECTED | Unusable; a reason is required |
| CLARIFICATION_REQUIRED | More information requested |

Every decision is audited and notifies the uploader. A rejected record always
carries a reason. Verification does not change the stored bytes or the hash.

## Visibility and association

| Visibility | Downloaders |
|---|---|
| PRIVATE | Uploader, administrators, auditors, and attached reviewers |
| REVIEWERS | Reviewers in addition to PRIVATE |
| ORGANIZATION | Any active member of the organization after verification |

AI evidence is always private and is limited to the uploader, administrators,
auditors, and evaluators. An evidence item may be associated with a bounty
submission, AI claim, complaint, asset valuation, or Atlas submission. The
server checks that the uploader may attach evidence to the chosen record.

## API

| Method | Path | Purpose |
|---|---|---|
| POST | `/evidence/uploads` | Declare a chunked upload |
| PUT | `/evidence/uploads/{id}/chunks` | Send a chunk with `X-DCMS-Chunk-Index` |
| POST | `/evidence/uploads/{id}/complete` | Assemble and create the record |
| DELETE | `/evidence/uploads/{id}` | Cancel an upload |
| GET | `/evidence` | List visible records, optionally by association |
| GET | `/evidence/{id}/download` | Authorized download; `?inline=1` for approved images |
| POST | `/evidence/{id}/review` | Admin/auditor decision |
| POST | `/evidence/{id}/retention` | Set a legal hold or retention date |

## Scanning and retention

Set `DCMS_EVIDENCE_SCANNER` to a command that accepts the stored object path and
exits non-zero on a detection. The scheduler scans a bounded batch; the manual
form is `dcms-server --scan-evidence <command>`. Results are recorded as
`PASSED` or `FAILED`, but the file remains quarantined until human review.
Without a configured scanner it stays `NOT_SCANNED`, and the UI must not claim
otherwise.

Evidence has a default 365-day retention date and a legal-hold flag. The
collector (`dcms-server --collect-evidence-garbage` or the scheduler) expires
partial uploads, marks expired items `DELETED`, clears profile-picture
references, and purges the content-addressed object after a 30-day tombstone.

## Limitations

There is no document conversion, video transcoding, or preview generator.
Quarantine plus human review remains the control. The assembled final hash step
reads the completed file into memory; the 20 MB default is sized for that. A
streaming hash pipeline is future work.
