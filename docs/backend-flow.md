# NewsTok backend

## Scope and data flow

The backend is C++17 with cpp-httplib, SQLite, libcurl, TinyXML2, and nlohmann/json.

1. On first startup, the database creates its schema and imports `backend/data/news.json` and `backend/data/comments.json` only if the matching SQLite tables are empty. Runtime reads and writes then use SQLite at `data/newstok.db` (or `NEWSTOK_DB_PATH`). The JSON files are retained as migration input.
2. The RSS worker downloads the published feed excerpts from [VnExpress](https://vnexpress.net/rss/tin-moi-nhat.rss), [Tuổi Trẻ](https://tuoitre.vn/home.rss), and [Thanh Niên](https://thanhnien.vn/rss/home.rss). It parses RSS/Atom, normalizes title/category/summary/date/image/source/link/tags, canonicalizes article URLs, and uses the unique canonical URL key to ignore duplicates.
3. If `OPENAI_API_KEY` is configured, a newly seen RSS description is sent to OpenAI's [Responses API](https://developers.openai.com/api/docs/guides/text) for a short Vietnamese summary. If no key is configured, the RSS description is returned as the source summary. If the API errors, the source description is retained and `summaryStatus` is `pending`; an admin can retry later.
4. The existing news and comments API paths continue to operate with SQLite. Feed requests use stored likes for a simple category-affinity rank and omit article IDs with a recorded view.

This collector uses RSS metadata/descriptions, keeps the publisher attribution and source URL, and does not scrape full article pages. VnExpress's RSS page says its RSS is supplied for personal/non-profit use, requires source identification, and reserves the right to request cessation; check each publisher's terms before public redistribution.

## Build and run (Windows / MSYS2 UCRT64)

Dependencies (install in MSYS2 UCRT64): `mingw-w64-ucrt-x86_64-gcc`, `mingw-w64-ucrt-x86_64-curl`, `mingw-w64-ucrt-x86_64-tinyxml2`, and `mingw-w64-ucrt-x86_64-sqlite`.

From PowerShell in `backend/`:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\run.ps1
```

Run backend-only tests:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Test
```

`build.ps1 -Test` runs an RSS XML fixture test (normalization, malformed XML, URL deduplication) and an isolated HTTP lifecycle test. The HTTP test starts a temporary database and disables the background network collector, so it will not modify the working database or contact RSS/AI services.

The backend reads environment variables directly; it does not load `.env` automatically. `.env.example` documents supported variables. Set `NEWSTOK_ADMIN_TOKEN` before using protected maintenance APIs. Optional `OPENAI_API_KEY` and `OPENAI_MODEL` enable AI summaries. `RSS_AUTO_COLLECT_MINUTES` defaults to 60 (minimum 5). `NEWSTOK_DISABLE_AUTO_COLLECT=1` disables the scheduler. `newstok_backend.exe --collect-once` runs a one-shot collection from the local process.

## API contract

| Method | URL | Request / response |
|---|---|---|
| GET | `/api/health` | Health status JSON |
| GET | `/api/news?category=Công%20nghệ&search=AI` | `{"status":"success","count":1,"data":[...]}`; both filters can be combined |
| GET | `/api/news/{id}` | Article object, including `summaryStatus`, source and original link |
| GET | `/api/news/{id}/summary` | `{"data":{"id":1,"summary":"...","summaryStatus":"ready|source|pending"}}` |
| GET | `/api/feed?userId=demo&limit=10&cursor=...` | Cursor feed, `nextCursor`, `hasMore` |
| POST | `/api/interactions` | `{"userId":"demo","newsId":1,"type":"view","durationMs":0}` |
| GET | `/api/news/{id}/comments` | `{"status":"success","count":0,"data":[]}` |
| POST | `/api/news/{id}/comments` | `{"name":"Reader","text":"Useful"}`; returns 201; name max 30 chars, text max 500 |
| POST | `/api/admin/collect` | Requires `X-Admin-Token: <NEWSTOK_ADMIN_TOKEN>`; starts RSS collection immediately |
| GET | `/api/admin/collector/runs` | Requires the same admin header; returns last 50 per-feed run records |
| POST | `/api/admin/news/{id}/summarize` | Requires the same admin header; retries an AI summary |

The historic article and comment API paths and response shapes remain. `userId` is still a demo caller-supplied ID, not an authenticated identity. Admin routes return 401 if no server token is configured.

## Tables and indexes

`schema.sql` documents the exact startup-created SQLite schema: `news` stores canonical URL, source metadata, excerpt/content, tags, summary and status; `comments` references news with cascade deletion; `interactions` records feed events and unique like/bookmark state; `collector_runs` records per-source results. Indexes support category/time feeds, article comments, user interaction lookup, and URL deduplication.

## QA cases

| Case | Expected |
|---|---|
| Comments GET → POST → GET | List loads; created comment persists in SQLite and appears in later GET |
| Empty/malformed/overlong comment | 400 JSON error; server remains responsive |
| Comments for an unknown article | 404 |
| Combined search/category | Both filters are applied |
| RSS duplicate links with tracking/query/fragment differences | One canonical article row; subsequent item counted duplicate |
| Malformed RSS XML | Collector reports an error without stopping other feeds |
| AI key absent / provider timeout | Source excerpt remains available; summary status stays pending/source and can be retried |
| Admin route with missing/wrong token | 401 |

Still outside this backend phase: user registration/login, signed identity, production-grade editorial review, full article extraction, Redis, rate-limit coordination across processes, and load proof for a 200 ms target. The configured rate limiter is per process and SQLite is intended for this local MVP/single-node setup.
