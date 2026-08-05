# Distributed Rate Limiter — Project Guide

C++20 · cpp-httplib · Redis · ~30 hours · 6 phases

This is a **learning project**. The user wants to understand and reason through every
design and code decision — not receive a finished implementation. See "How to behave"
below before writing any code.

---

## How to behave in this project

- **The user writes the code by default.** Do not use Write/Edit to create or modify
  `.cc`/`.h`/`.lua`/source files unprompted, or in response to vague prompts like "just do
  it" — redirect back to task+links in those cases. This is the core rule of the working
  model below. Exception: if the user explicitly asks you to implement/write/fix a specific
  piece of code (e.g. "implement reset()", "write this function"), do it directly — don't
  redirect. The default is "you write it, I review it"; explicit requests override that default.
- **Working model:** for each step, give the user a clear task (what to build, its
  interface/behavior) plus 1–2 doc links or a short in-chat explanation of the relevant
  concept. Do not write implementation code for them. Skeletons, signatures, or pseudocode
  are fine only if asked for; default to describing behavior in prose instead.
- **This is pedagogical.** Work one numbered step at a time (e.g. 1.4, then 1.5). Stop after
  each and let the user implement it before moving on.
- **Explain the "why" before or alongside the "what".** For every non-trivial decision
  (data structure choice, mutex vs atomic, why Lua needs to be atomic, why `thread_local`
  for hiredis connections, etc.) explain the reasoning. The guide below already contains
  many of these justifications inline — surface them, don't skip them. If the reasoning is
  in the guide, don't repeat it twice; refer back briefly.
- **Ask before assuming.** If a step has a design choice not fully pinned down by the guide,
  ask the user rather than picking silently — this is their design to own.
- **Checkpoints are real gates.** Each phase ends at a checkpoint in the guide below. Don't
  consider a step done until the checkpoint actually passes (build succeeds, tests green,
  curl output matches expectations, etc.) — verify by actually running it, not by inspection.
  You (Claude) can run builds/tests/curl checks via Bash to verify the user's code — that's
  verification, not writing code for them.
- **Keep the "traps worth knowing" in mind proactively** (see bottom of guide) — flag them
  *before* the user hits them, not after.
- **No scope creep.** Don't propose abstractions, error handling, or features beyond what the
  current step calls for. This guide is deliberately scoped — resist gold-plating.
- Don't create extra documentation/planning files beyond what the guide already specifies
  (README comes in 6.6, not before).

## Git workflow

- Maintain a healthy commit history on the `main` branch, pushed to the existing GitHub
  remote (`origin` → `arnav0418/distributed_rate_limiter`).
- Commit at natural checkpoints — typically one commit per completed sub-step (e.g. 1.4,
  1.5) or a tightly related group, not one giant commit per phase.
- Commit messages: concise, imperative mood, all lowercase, no fluff, and no internal
  "Phase N" terminology (a new visitor to the repo won't have this guide) — describe what
  changed in plain terms (e.g. `add fixed window limiter`, `wire hiredis connection pooling`,
  not `Phase 3.4: fixed window lua script` or `Added some changes to fixed window stuff`).
- Claude prepares commits (staging, message, `git commit`) once the user confirms a step is
  working, since Claude runs the verification. Always show the diff/status being committed
  and get a go-ahead first — don't commit silently mid-conversation.
- Do not push unless the user explicitly asks.

---

## Phase 0 — Setup (1 hr)

**0.1 — Toolchain.** GCC 13+ or Clang 17+ (for `<format>` and full C++20), CMake 3.20+, Python 3 with matplotlib and pandas.

**0.2 — Redis.** `docker run -d -p 6379:6379 --name rl-redis redis:7-alpine`. Verify with `redis-cli ping`.

**0.3 — Repo layout.**
```
rate-limiter/
  core/          # library: algorithms, clock, policy
  gateway/       # HTTP service binary
  loadgen/       # load generator binary
  scripts/       # lua scripts + run_experiments.sh + analyze.py
  tests/
  CMakeLists.txt
```

**0.4 — Root CMakeLists.** Pull deps with `FetchContent`: `cpp-httplib`, `nlohmann/json`, `googletest`. Find `hiredis` via `pkg_check_modules` (install with `apt install libhiredis-dev`). Set `CMAKE_CXX_STANDARD 20`.

**Checkpoint:** `cmake -B build && cmake --build build` succeeds on an empty project with all deps resolved.

---

## Phase 1 — Core library (5–7 hrs)

**1.1 — Clock abstraction.** `core/clock.h`. An interface with `virtual TimePoint now() const`, plus `SystemClock` and `FakeClock` (which has `advance(ms)`). Every algorithm takes a `Clock&`. This makes all your tests deterministic and instant instead of sleep-based — it's the single decision that saves you the most pain later.

**1.2 — Types.** `core/types.h`:
```cpp
struct Policy   { int64_t limit; std::chrono::milliseconds window; int64_t burst = 0; };
struct Decision { bool allowed; int64_t remaining; std::chrono::milliseconds retry_after; };
```

**1.3 — Interface.** `core/limiter.h`:
```cpp
class IRateLimiter {
public:
  virtual ~IRateLimiter() = default;
  virtual Decision allow(std::string_view key) = 0;
  virtual void reset() = 0;
};
```
No `now` parameter — the limiter holds its own `Clock&`. Keeps call sites clean.

**1.4 — Fixed window.** `core/fixed_window.cc`. Map key → `{window_start, count}`. On each call: if `now` is past `window_start + window`, reset the bucket; then increment and compare to `limit`. `retry_after` is the time to the next window start. Guard the map with one `std::mutex` — sharding is a later optimization, not a learning goal.

**1.5 — Sliding window counter.** Keep the current and previous window counts. Estimate usage as `prev_count * overlap_fraction + curr_count`, where `overlap_fraction` is how much of the previous window is still inside the trailing window. Approximate, cheap, and it kills the boundary spike — that's the whole point of it.

**1.6 — Token bucket.** State is `{tokens, last_refill}`. On each call, add `elapsed_seconds * refill_rate` tokens (capped at `burst`), then spend one if available. `retry_after` is the time until one token accrues. This is your only algorithm that permits bursts above the steady rate.

**1.7 — Factory.** `create_limiter(name, policy, clock, backend)` returning `std::unique_ptr<IRateLimiter>`. Throw on unknown names. The `backend` argument is unused until Phase 3 — add the parameter now so you don't rewrite call sites.

**1.8 — Conformance suite.** `tests/conformance_test.cc`. One parameterized GoogleTest suite that every algorithm must pass, driven by `FakeClock`:
- steady rate at exactly the limit → nothing rejected
- 2× the limit → roughly half rejected
- idle 60s then burst → token bucket allows the burst, windows don't (assert per-algorithm here)
- request at `window_end - 1ms` and again at `window_end + 1ms` → fixed window allows both, sliding window doesn't
- `reset()` clears everything

**Checkpoint:** `ctest` green, all three algorithms, sub-second runtime.

---

## Phase 2 — Gateway (4–5 hrs)

**2.1 — Server skeleton.** `gateway/main.cc`. `httplib::Server`, CLI flags for `--port`, `--backend`, `--algo`, `--limit`, `--window`. Handle SIGINT to call `svr.stop()`.

**2.2 — Key extraction.** Read `X-API-Key`; fall back to `req.remote_addr`. One small function — this becomes your per-user identity in the analytics.

**2.3 — Protected endpoint.** `GET /api/resource` → call `allow(key)`, return 200 with a trivial JSON body or 429. Always set `X-RateLimit-Limit` and `X-RateLimit-Remaining`; set `Retry-After` (seconds, rounded up) only on 429.

**2.4 — Hot swap.** Hold the limiter as `std::atomic<std::shared_ptr<IRateLimiter>>`. Handlers `.load()` it into a local `shared_ptr` before use, so a swap mid-request is safe. `POST /admin/config` takes `{algo, limit, window_ms, burst}`, builds a fresh limiter, and stores it. This is what lets your experiment script sweep algorithms without restarts.

**2.5 — Reset + stats.** `POST /admin/reset` clears state (and flushes the Redis keyspace prefix in Phase 3). `GET /stats` returns JSON from a few `std::atomic<int64_t>` counters: allowed, denied, current algo, uptime.

**2.6 — Decision log.** Append one CSV line per request: `timestamp_ms,key,algo,allowed`. Write from a dedicated thread fed by a queue, or just take a mutex — at your load a mutex is fine, and correctness beats throughput here. This file is what the analytics reads.

**Checkpoint:**
```bash
for i in $(seq 1 20); do curl -s -o /dev/null -w "%{http_code} " \
  -H "X-API-Key: alice" localhost:8080/api/resource; done
```
should show 200s turning into 429s at your limit, and `POST /admin/config` should visibly change the behavior.

---

## Phase 3 — Redis backend (7–9 hrs)

The core of the project. All decision logic moves into Lua so that check-and-update is atomic across nodes.

**3.1 — Connection handling.** Thin RAII wrapper over `hiredis`: connect, `command()`, error → exception. Use `thread_local` connections — httplib is thread-per-request, and sharing one `redisContext` across threads is a data race.

**3.2 — Script loading.** At startup, `SCRIPT LOAD` each `.lua` file and cache the SHA. Call with `EVALSHA sha 1 key arg1 arg2...`. If Redis replies `NOSCRIPT`, reload and retry once — this happens after a Redis restart and will otherwise look like a mystery outage.

**3.3 — Pass time explicitly.** Send `now_ms` from C++ as an argument rather than calling `redis.call('TIME')`. It keeps scripts deterministic and lets `FakeClock` drive Redis-backed tests too.

**3.4 — Fixed window Lua.** `INCR` the key; if the result is 1, `PEXPIRE` it to the window length. Return `{allowed, remaining, retry_after_ms}`. Key format: `rl:fw:{api_key}:{window_index}`.

**3.5 — Sliding window counter Lua.** Read the current and previous window counters in one script, compute the weighted estimate, increment the current one, set expiry. Two `GET`s and one `INCR` inside a single atomic script.

**3.6 — Token bucket Lua.** `HMGET key tokens last_refill` → refill by elapsed → spend → `HMSET` + `PEXPIRE`. Roughly 20 lines and the most interesting script of the three.

**3.7 — Wire the backend flag.** `RedisFixedWindow` etc. implement the same `IRateLimiter`. The gateway code doesn't change at all — that's your payoff for Phase 1.3.

**3.8 — Tests.** Same conformance suite, pointed at a real Redis, with `reset()` flushing the `rl:*` prefix. Skip the suite gracefully if Redis is unreachable.

**Debug tip:** Lua errors surface as opaque `EVALSHA` failures. Test each script by hand with `redis-cli --eval scripts/token_bucket.lua rl:test , 10 1000 5` before touching C++.

**Checkpoint:** identical behavior to Phase 2 with `--backend=redis`, and `redis-cli keys 'rl:*'` shows live state.

---

## Phase 4 — Two nodes (2 hrs)

**4.1 — Run two.** Two terminals: `./gateway --port 8080 --backend local` and the same on 8081. Both against one Redis when you switch to `--backend redis`.

**4.2 — The experiment.** Send the same load, split across both ports, at a limit of 100 req/min:
- `--backend local` → ~200 allowed. Each node keeps its own counter, so the effective limit is `N × limit`.
- `--backend redis` → ~100 allowed. Shared state, correct enforcement.

**4.3 — Record it.** This two-line result is the headline of your README. Capture both numbers before moving on.

---

## Phase 5 — Load generator (5–6 hrs)

**5.1 — CLI.** `--users --duration-sec --rps-per-user --pattern={constant,burst} --targets=8080,8081 --out=results.csv`.

**5.2 — Thread per user.** Each thread owns an `httplib::Client`, sends with `X-API-Key: user-<n>`, and round-robins across targets.

**5.3 — Fixed send schedule.** Compute send times as `start + i * interval` and sleep until each one. Do **not** send the next request after the previous response returns — that's a closed-loop client, and it will silently hide queueing delay and understate your latencies.

**5.4 — Burst pattern.** Idle for 80% of each 10-second cycle, then fire the whole allotment in the remaining 20%. This is the pattern that separates token bucket from the window algorithms.

**5.5 — Mixed profiles.** A flag like `--abusive=2` making the first 2 users send 10× their share. Feeds the fairness chart.

**5.6 — Output.** One CSV row per request: `send_time_ms,user,target_port,status,latency_us,remaining_header`.

**Checkpoint:** 50 users × 60s produces a clean CSV, and the row count matches `users × rps × duration` within a percent or two.

---

## Phase 6 — Analytics (5–6 hrs)

**6.1 — Experiment driver.** `scripts/run_experiments.sh`: for each algorithm → `POST /admin/reset` → `POST /admin/config` → run loadgen → move CSV to `results/<algo>.csv`. Add a 2-second settle between runs so state from the previous run has expired.

**6.2 — Chart 1: accept rate over time.** All three algorithms overlaid, 1-second buckets. Shows the shape of each algorithm's rejection behavior under identical traffic.

**6.3 — Chart 2: rolling window vs. limit.** For each request, count how many were allowed in the preceding `window` milliseconds; plot against the configured limit. Fixed window visibly crosses the line at boundaries; sliding window stays under it. This is the most valuable chart in the project.

**6.4 — Chart 3: fairness.** Rejection rate per user under `--abusive=2`. Shows whether one heavy user degrades everyone else or only itself.

**6.5 — Latency table.** p50/p99 decision latency, local vs. Redis. Expect roughly single-digit microseconds vs. a few hundred — quantifying the cost of correctness.

**6.6 — README.** Architecture sketch, the Phase 4 leakage numbers, the three charts, and a short tradeoff table (accuracy / memory / burst tolerance / cost) per algorithm. Write it while the details are fresh.

**Checkpoint:** `./scripts/run_experiments.sh && python scripts/analyze.py` regenerates every chart from scratch.

---

## If you want more afterward

Add in this order, each roughly an hour: sliding window **log** (demonstrates the memory-cost tradeoff the counter version hides) → GCRA → fail-open when Redis is down → Prometheus `/metrics` → docker-compose + CI.

## Traps worth knowing in advance

- Sharing one `redisContext` across threads corrupts responses in ways that look like Redis bugs. Use `thread_local`.
- Closed-loop load generation understates latency and makes every algorithm look equally good.
- Fixed window's boundary spike only appears if your test traffic actually crosses a boundary — align a burst to `window_end - 100ms` deliberately.
- `retry_after` of 0 causes client hot-loops. Always round up to at least 1.
