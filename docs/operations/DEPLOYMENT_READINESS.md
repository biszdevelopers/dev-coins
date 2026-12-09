# Deployment readiness

This document records the operating configuration for a self-hosted DCMS
installation. It does not claim that a production deployment has been performed.

## TLS reverse proxy

Terminate TLS at a reverse proxy and keep the application on a private loopback
interface. Set `DCMS_COOKIE_SECURE=true` and `DCMS_TRUST_PROXY=true` behind the
proxy. The following nginx fragment is a starting point, not a tested
deployment:

```nginx
server {
    listen 443 ssl http2;
    server_name dcms.example.edu;

    ssl_certificate     /etc/ssl/certs/dcms.crt;
    ssl_certificate_key /etc/ssl/private/dcms.key;
    ssl_protocols       TLSv1.2 TLSv1.3;
    add_header Strict-Transport-Security "max-age=31536000" always;

    client_max_body_size 22m;
    proxy_read_timeout 120s;

    location / {
        proxy_pass http://127.0.0.1:8080;
        proxy_set_header Host $host;
        proxy_set_header X-Forwarded-For $proxy_add_x_forwarded_for;
        proxy_set_header X-Forwarded-Proto https;
    }
}

server {
    listen 80;
    server_name dcms.example.edu;
    return 301 https://$host$request_uri;
}
```

Verify after deployment: secure cookie flags, HSTS, redirects, CSRF rejection,
upload limits, and the WebSocket upgrade path. The application's own global
request limiter is 600 requests per minute per client IP; keep a proxy limit as
well.

## Backup and restore

`scripts/restore-drill.py` dumps the configured database, restores it into a
scratch database, compares row counts, starts a second server against the
restored copy on port 18081, and confirms health. Run it after schema or backup
tooling changes.

Production backups must be encrypted and stored outside the application host.
The restore drill does not replace a retention or off-site policy.

## High availability decision

The accepted topology is a single PostgreSQL primary for club scale. The
decision and residual risk are in
[DECISIONS.md](../development/DECISIONS.md#adr-013-single-postgresql-primary-for-club-scale).
If a deployment requires automatic failover, add a streaming replica and a
managed failover procedure before claiming high availability. Until then, the
measured restore drill is the recovery path.

## Evidence scanning

Set `DCMS_EVIDENCE_SCANNER` to an installed scanner command that accepts a file
path and exits non-zero for a detection. The scheduler scans a small batch each
minute; `dcms-server --scan-evidence <command>` runs a bounded manual pass.
Uploads remain quarantined and `NOT_SCANNED` when no command is configured.

## Rate limiting and sessions

- Login, MFA, and lifecycle actions have separate in-process throttles.
- The global API limiter is in-process. A restart resets the counters.
- If the deployment runs multiple application processes or requires durable
  throttles, move both to a shared store before scaling out.

## Accessibility

`pnpm test:browser` includes an axe-core scan of the login page and the member
sections using WCAG 2.0/2.1 A and AA tags. It is an automated check, not a
substitute for a manual assistive-technology review.

## Load result

On 2026-12-09, `python scripts/load-test.py --requests 200 --concurrency 8`
against the local authenticated `/wallets` path returned 0 errors, 877 requests
per second, p50 4.32 ms, p95 25.68 ms, and max 52.18 ms. This is a single-host
development measurement, not a production capacity claim.

## Browser support

The ES5 bundle is parse-checked. Automated browser tests cover current Chromium.
IE11 runtime support is explicitly not claimed; see
[DECISIONS.md](../development/DECISIONS.md#adr-012-ie11-is-not-a-runtime-target).
