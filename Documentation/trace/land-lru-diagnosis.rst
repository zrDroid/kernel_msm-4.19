.. SPDX-License-Identifier: GPL-2.0

Land/4.19: LRU accounting capture (diagnostic branch only)
=========================================================

Do not merge this instrumentation into the regular kernel. The baseline
was the land/4.19 kernel at b22b61aa0b3c. The instrumented paths are
unchanged in the PR's target baseline. This is not a fix. Neither the
SIGKILL reaper nor the original WARN_ONCE and counter handling is changed.

What is captured
----------------

* Each memcg booking records its node, zone, LRU number, signed delta,
  balance before and intended balance after (before any existing recovery),
  and symbolized caller. ``bad=1`` uses the exact condition of the original
  check, separately from whether WARN_ONCE prints.
* Page events identify ordinary additions and deletions, final-release
  deletions, and the individual successful members of bulk isolation. They
  report the charged LRU vector's memcg, PFN (hex), original flags (hex)
  and page count. In final release the PFN and original flags are sampled before
  clearing PG_lru and before page_off_lru().
  A bulk member is not a second balance delta: match the members by
  node/zone/LRU to the ensuing batched debit. Pure list reordering does
  not change a balance and is not recorded.
* Both sides of an on-LRU swapcache charge are recorded through the same
  debit/credit hooks, with different memcg identities. An already-isolated
  page has no LRU debit solely for a memcg change. Pagevec insertion,
  activation/deactivation, lazyfree, compaction/migration isolation and
  putback, mlock, and active-list reinsertion are covered by the same
  hooks. The memcg number is the memory CSS lifetime serial, not a Linux
  PID or a userspace cgroup inode. It is not recycled like the short swap
  memcg ID.
* TLB events bracket gather creation and the batch-free call, with
  boot-local (hashed in text) gather and mm pointers, and caller symbols.
  An intervening LRU event is context, not proof it concerns that mm:
  draining a pagevec may release unrelated pages. Existing ``oom`` trace
  events provide the reaper queue and victim PIDs. No new hooks in the
  signal or reaper code are needed.

Capture assumptions: this land target has a single memory node. All
underflow checks are serialized by its existing LRU lock. An unfiltered
one-shot snapshot trigger on a separate event saves the trace in a
preallocated second ring, even if the corresponding balance record could
not be reserved. The raw tracepoint is invoked before WARN_ONCE. The
trigger-only event is not itself written to the buffer. This is an
in-memory snapshot, not crash persistence. Save it before a reboot.

Arm the capture
---------------

Use an already-authorized root ADB shell (the commands below assume
``adb shell id -u`` prints 0). Do not make SELinux permissive for tracing.
If neither tracefs path is accessible, use the authorized debug setup
for the diagnostic kernel. Do not mount or relax policy on a production
device to obtain these traces.

The selected land boot config already includes vendor/feature/kprobes.config.
This diagnostic branch makes FTRACE and TRACER_SNAPSHOT explicit in that
fragment; existing KPROBE_EVENTS selects TRACING/EVENT_TRACING. Verify
the resulting config and the event files on the later test kernel. No
event is enabled at boot and no diagnostic trace instance is created
until the commands below. Do not run these commands against a kernel
without this patch.

.. code-block:: sh

   adb shell -T sh <<'ADB'
   set -eu
   test "$(id -u)" = 0
   T=/sys/kernel/tracing
   [ -d "$T/instances" ] || T=/sys/kernel/debug/tracing
   test -d "$T/events/lru_diag"
   I="$T/instances/land-lru"
   mkdir "$I"  # fail if a prior capture exists; collect it first
   cd "$I"
   echo 0 > tracing_on
   echo nop > current_tracer
   echo global > trace_clock
   echo 256 > buffer_size_kb
   echo 1 > options/overwrite
   test -f snapshot
   for ev in page balance tlb; do
       echo 1 > "events/lru_diag/lru_diag_$ev/enable"
   done
   for ev in wake_reaper start_task_reaping finish_task_reaping skip_task_reaping; do
       echo 1 > "events/oom/$ev/enable"
   done
   echo 1 > tracing_on
   echo LAND_LRU_BEGIN > trace_marker
   echo snapshot:1 > events/lru_diag/lru_diag_underflow/trigger
   grep -Eq '^snapshot:count=[01]$' events/lru_diag/lru_diag_underflow/trigger
   cat events/lru_diag/lru_diag_underflow/trigger
   cat buffer_total_size_kb
   ADB

Let the normal workload run. Do not force a kernel OOM or disable the
reaper. Do not use a PID or LRU-type filter: the task that frees a page
need not have charged it and the same page can move between LRUs. After
arming, ``snapshot:count=0`` means the one shot was consumed. There is a
short interval between starting tracing and arming the trigger. A
balance record in that interval is not itself proof a snapshot was
taken. Use the trigger state, snapshot and last negative balance together.

Collect and disarm
------------------

.. code-block:: sh

   adb shell -T sh <<'ADB' > land-lru-status.txt
   set -eu
   T=/sys/kernel/tracing
   [ -d "$T/instances/land-lru" ] || T=/sys/kernel/debug/tracing
   cd "$T/instances/land-lru"
   cat events/lru_diag/lru_diag_underflow/trigger
   cat buffer_total_size_kb
   for s in per_cpu/cpu*/stats; do echo "$s"; cat "$s"; done
   ADB
   adb shell -T sh <<'ADB' > land-lru-snapshot.txt
   set -eu
   T=/sys/kernel/tracing
   [ -d "$T/instances/land-lru" ] || T=/sys/kernel/debug/tracing
   cd "$T/instances/land-lru"
   grep -qx 'snapshot:count=0' events/lru_diag/lru_diag_underflow/trigger ||
       { echo "No automatic snapshot yet" >&2; exit 1; }
   cat snapshot
   ADB

If the one shot has not fired, leave it armed, or stop and read ``trace``
instead of ``snapshot`` for a manual capture labeled as such. Once you
have saved the output, remove just this instance and its probes:

.. code-block:: sh

   adb shell -T sh <<'ADB'
   set -eu
   T=/sys/kernel/tracing
   [ -d "$T/instances/land-lru" ] || T=/sys/kernel/debug/tracing
   I="$T/instances/land-lru"
   echo 0 > "$I/tracing_on"
   echo '!snapshot' > "$I/events/lru_diag/lru_diag_underflow/trigger"
   echo 0 > "$I/events/enable"
   rmdir "$I"
   ADB

To stop and save a manual capture, run the collection command with its
grep guard removed and replace ``cat snapshot`` by
``echo 0 > tracing_on; cat trace`` before removing the instance. Never
write to the instance's ``snapshot`` file during automatic capture. Do
not use ``trace_pipe``, which drains history.

Interpret and check for loss
----------------------------

.. code-block:: sh

   grep -E 'entries-in-buffer|LAND_LRU_BEGIN|lru_diag_balance:.*bad=1|task_reaping' land-lru-snapshot.txt
   python3 - land-lru-snapshot.txt <<'PY'
   import re
   import sys
   from pathlib import Path

   data = Path(sys.argv[1]).read_text()
   header = re.search(r'entries-in-buffer/entries-written: (\d+)/(\d+)', data)
   if header:
       kept, written = map(int, header.groups())
       print("overwritten records reported by snapshot:", written - kept)
   else:
       print("missing snapshot accounting header")
   seq = sorted(int(n) for n in re.findall(
       r'lru_diag_(?:page|balance|tlb): seq=(\d+)', data))
   gaps = [(a + 1, b - 1) for a, b in zip(seq, seq[1:]) if b > a + 1]
   print("internal missing sequence ranges:", len(gaps), gaps[:10])
   if not seq:
       print("no diagnostic records")
   if 'LAND_LRU_BEGIN' not in data:
       print("capture start not retained")
   bad = [line for line in data.splitlines()
          if 'lru_diag_balance:' in line and 'bad=1' in line]
   print("first retained bad booking:", bad[0] if bad else "missing")
   PY

The double-buffer swap means the live per-CPU ``stats`` after the trigger
describe the *new* live ring, not the saved ring. In the automatic snapshot,
the header shows overwrites; the LRU event sequence detects missing records
between retained LRU events (including failed reservations). The BEGIN
marker and final ``bad=1`` help detect loss at the ends. Sequence numbers
do not cover OOM events; the snapshot header applies to the whole ring.
A missing BEGIN, gap, or missing fault record limits what can be proved.
The first visible underflow is not necessarily the first wrong booking.

With a complete sequence, start at ``bad=1``, then follow its preceding
page event or matching batch and walk backwards by PFN, memcg serial,
node, zone and LRU. LRU indices are 0 inactive anon, 1 active anon,
2 inactive file, 3 active file, 4 unevictable. Page operations are
0 add, 1 delete, 2 final delete (flags before clearing), 3 batch member.
TLB phases are 0 gather, 1 free begin, 2 free end. A PFN can be reused
after a final free; do not infer object continuity across it. If the
preceding credit is outside the capture, a wrong bucket and a missing
credit cannot be distinguished reliably. Trigger context and PFN data
are sensitive kernel diagnostics; keep captures private.

Resource use and acceptance checks
----------------------------------

Two buffers at 256 KiB per possible tracing CPU on an eight-CPU land
target give about 4 MiB of ring capacity. Page rounding, reader pages
and trace metadata add a small amount; ``buffer_total_size_kb``
reports the configured live side only. No per-page table, scan, extra
references, or unbounded allocation is introduced. Arming preallocates
the spare; the first hit swaps rings without copying or allocating.

Off: the page and TLB call sites only test the tracepoint static keys
(patched out with jump labels), with no counter updates or metadata
reads for the diagnosis. On: typically two fixed-size records per LRU
move leg (page plus balance), one 64-bit sequence increment per record,
one per member plus a balance per zone for bulk isolation, and a few
records per TLB batch. Records keep the original lock held somewhat
longer, so there is real overhead under heavy reclaim, and the short
ring can wrap quickly. No numeric CPU cost has been measured. Turn it
off after capturing a usable occurrence.

Later device acceptance: check a fresh instance emits no events before
arming; verify ordinary additions/deletions and batched isolation
without forced pressure; on a naturally occurring failure verify the
one shot fired, the snapshot starts where expected, and the original
warning and reaper behavior remain unchanged. After removal, check no
LRU events remain subscribed. Static review alone cannot establish
effective retention, on-device overhead or causality.

Focused ownership pass (instead of streaming)
---------------------------------------------

Use this profile after the full trace showed a page credited to one memcg
and later debited from another without an intervening LRU move. It retains
only active-anon root pagevec insertions, vector/owner mismatches at pagevec
insertion or final release, active-anon writes through the non-LRU-aware
charge or migration helper, and unexpected listed active-anon uncharge. Normal LRU-aware charging still removes/reinserts an already
listed page under the same node lock; these hooks do not modify that path.
Legacy memsw swapout and task charge migration are not active on the
land cgroup-v2 profile. No cgroup-ID or PID filter is required.

The event uses PFN, flags, boot-local hashed memcg pointer tokens and a CSS
serial. It never dereferences the pointer sampled from the page. A root
fallback has no actual owner token but does have a chosen root token;
an explicitly root-charged page has both. For vector events (sites 0 and
1), ``chosen`` and ``css`` identify the vector owner, and both flag and owner
fields repeat one observation. For writes (sites 2--4), the two values
bracket the original store, ``chosen`` is unset, and ``css`` is the requested
new charge or zero for a clear. Sites: 0 pagevec add, 1 final deletion,
2 normal charge, 3 migration charge, 4 final uncharge.
``suspect=1`` means either the observed owner (including root fallback)
disagreed with the chosen vector or an active-anon page had PG_lru in
at least one sample around an ownership store outside the LRU-aware
path. The latter is a lead, not proof the bit stayed set during the
write. An off-LRU active charge is useful context for a change between
vector lookup and SetPageLRU; it is not itself a violation. This does
not walk the physical list or retain page references. Code and event
filter do not repair any discrepancy.

With authorized root ADB and SELinux still enforcing, arm a new instance
soon after boot. Do not enable the high-volume page, balance and TLB
events for this run. Both stop triggers are instance-local; the first
observed suspect event or underflow freezes the ring without doing
host I/O while the phone is generating events.

.. code-block:: sh

   adb shell -T sh <<'ADB'
   set -eu
   test "$(id -u)" = 0
   test "$(getenforce)" = Enforcing
   T=/sys/kernel/tracing
   [ -d "$T/instances" ] || T=/sys/kernel/debug/tracing
   test -d "$T/events/lru_diag/lru_diag_owner"
   I="$T/instances/land-lru-owner"
   mkdir "$I"
   cd "$I"
   echo 0 > tracing_on
   echo nop > current_tracer
   echo global > trace_clock
   echo 256 > buffer_size_kb
   echo 1 > options/overwrite
   O=events/lru_diag/lru_diag_owner
   U=events/lru_diag/lru_diag_underflow
   echo 1 > "$O/enable"
   echo 1 > "$U/enable"
   echo 'traceoff:1 if suspect == 1' > "$O/trigger"
   echo 'traceoff:1' > "$U/trigger"
   grep -Eq '^traceoff:count=1 if suspect == 1$' "$O/trigger"
   grep -qx 'traceoff:count=1' "$U/trigger"
   cat /proc/uptime
   echo 1 > tracing_on
   echo LAND_LRU_OWNER_BEGIN > trace_marker
   echo 'Owner capture armed'
   ADB

Use the usual workload. After the run, read the bounded buffer once
rather than draining a live pipe. If neither trigger fired, this command
stops recording and saves a manual capture labeled by both trigger
states. A consumed trigger with a missing matching trace line is
incomplete evidence. A start marker and contiguous owner sequence do
not cover time before arming, or stores outside the instrumented paths.

.. code-block:: sh

   adb shell -T sh <<'ADB' > land-lru-owner.txt
   set -eu
   T=/sys/kernel/tracing
   [ -d "$T/instances/land-lru-owner" ] || T=/sys/kernel/debug/tracing
   I="$T/instances/land-lru-owner"
   cd "$I"
   O=events/lru_diag/lru_diag_owner
   U=events/lru_diag/lru_diag_underflow
   uname -r
   cat "$O/trigger" "$U/trigger"
   echo 0 > tracing_on
   for s in per_cpu/cpu*/stats; do echo "$s"; cat "$s"; done
   cat trace
   echo '!traceoff' > "$O/trigger"
   echo '!traceoff' > "$U/trigger"
   echo 0 > events/enable
   cd "$T"
   rmdir "$I"
   ADB

The ring uses about 2 MiB on the eight-CPU land target (plus tracing
metadata); the text dump is bounded by the retained records, not by
how long the device is used. Use the per-CPU overrun, commit overrun
and dropped counts and the trace header when checking retention. The
sequence is shared with the older diagnostics, so only interpret gaps
as loss when no other sequenced diagnostic events were active.
