/* SPDX-License-Identifier: GPL-2.0 */
#undef TRACE_SYSTEM
#define TRACE_SYSTEM lru_diag

#if !defined(_TRACE_LRU_DIAG_H) || defined(TRACE_HEADER_MULTI_READ)
#define _TRACE_LRU_DIAG_H

#include <linux/tracepoint.h>

TRACE_EVENT(lru_diag_page,
	TP_PROTO(u64 seq, u64 memcg, int nid, int zid, int lru, int op,
		 int nr, unsigned long pfn, unsigned long flags, unsigned long ip),
	TP_ARGS(seq, memcg, nid, zid, lru, op, nr, pfn, flags, ip),

	TP_STRUCT__entry(
		__field(u64, seq)
		__field(u64, memcg)
		__field(unsigned long, pfn)
		__field(unsigned long, flags)
		__field(unsigned long, ip)
		__field(int, nid)
		__field(int, zid)
		__field(int, lru)
		__field(int, op)
		__field(int, nr)
	),

	TP_fast_assign(
		__entry->seq = seq;
		__entry->memcg = memcg;
		__entry->pfn = pfn;
		__entry->flags = flags;
		__entry->ip = ip;
		__entry->nid = nid;
		__entry->zid = zid;
		__entry->lru = lru;
		__entry->op = op;
		__entry->nr = nr;
	),

	TP_printk("seq=%llu memcg=%llu nid=%d zid=%d lru=%d op=%d nr=%d pfn=%lx flags=%lx ip=%pS",
		  __entry->seq, __entry->memcg, __entry->nid, __entry->zid,
		  __entry->lru, __entry->op, __entry->nr, __entry->pfn,
		  __entry->flags, (void *)__entry->ip)
);

TRACE_EVENT(lru_diag_balance,
	TP_PROTO(u64 seq, u64 memcg, int nid, int zid, int lru, int delta,
		 long before, long after, int bad, unsigned long ip),
	TP_ARGS(seq, memcg, nid, zid, lru, delta, before, after, bad, ip),

	TP_STRUCT__entry(
		__field(u64, seq)
		__field(u64, memcg)
		__field(long, before)
		__field(long, after)
		__field(unsigned long, ip)
		__field(int, nid)
		__field(int, zid)
		__field(int, lru)
		__field(int, delta)
		__field(int, bad)
	),

	TP_fast_assign(
		__entry->seq = seq;
		__entry->memcg = memcg;
		__entry->before = before;
		__entry->after = after;
		__entry->ip = ip;
		__entry->nid = nid;
		__entry->zid = zid;
		__entry->lru = lru;
		__entry->delta = delta;
		__entry->bad = bad;
	),

	TP_printk("seq=%llu memcg=%llu nid=%d zid=%d lru=%d delta=%d before=%ld after=%ld bad=%d ip=%pS",
		  __entry->seq, __entry->memcg, __entry->nid, __entry->zid,
		  __entry->lru, __entry->delta, __entry->before, __entry->after,
		  __entry->bad, (void *)__entry->ip)
);

/*
 * Trigger-only in the documented capture. The unfiltered snapshot action
 * runs without reserving a record, even if the balance record was lost.
 */
TRACE_EVENT(lru_diag_underflow,
	TP_PROTO(int nid),
	TP_ARGS(nid),
	TP_STRUCT__entry(__field(int, nid)),
	TP_fast_assign(__entry->nid = nid;),
	TP_printk("nid=%d", __entry->nid)
);

TRACE_EVENT(lru_diag_tlb,
	TP_PROTO(u64 seq, const void *gather, const void *mm, int phase,
		 int fullmm, unsigned long ip),
	TP_ARGS(seq, gather, mm, phase, fullmm, ip),

	TP_STRUCT__entry(
		__field(u64, seq)
		__field(const void *, gather)
		__field(const void *, mm)
		__field(int, phase)
		__field(int, fullmm)
		__field(unsigned long, ip)
	),

	TP_fast_assign(
		__entry->seq = seq;
		__entry->gather = gather;
		__entry->mm = mm;
		__entry->phase = phase;
		__entry->fullmm = fullmm;
		__entry->ip = ip;
	),

	TP_printk("seq=%llu gather=%p mm=%p phase=%d fullmm=%d ip=%pS",
		  __entry->seq, __entry->gather, __entry->mm, __entry->phase,
		  __entry->fullmm, (void *)__entry->ip)
);

TRACE_EVENT(lru_diag_owner,
	TP_PROTO(u64 seq, unsigned long pfn, int site, bool suspect,
		 unsigned long flags_before, unsigned long flags_after,
		 const void *before, const void *after, const void *chosen,
		 u64 css, unsigned long ip),
	TP_ARGS(seq, pfn, site, suspect, flags_before, flags_after,
		before, after, chosen, css, ip),

	TP_STRUCT__entry(
		__field(u64, seq)
		__field(unsigned long, pfn)
		__field(int, site)
		__field(bool, suspect)
		__field(unsigned long, flags_before)
		__field(unsigned long, flags_after)
		__field(const void *, before)
		__field(const void *, after)
		__field(const void *, chosen)
		__field(u64, css)
		__field(unsigned long, ip)
	),

	TP_fast_assign(
		__entry->seq = seq;
		__entry->pfn = pfn;
		__entry->site = site;
		__entry->suspect = suspect;
		__entry->flags_before = flags_before;
		__entry->flags_after = flags_after;
		__entry->before = before;
		__entry->after = after;
		__entry->chosen = chosen;
		__entry->css = css;
		__entry->ip = ip;
	),

	TP_printk("seq=%llu pfn=%lx site=%d suspect=%u flags=%lx/%lx owner=%p/%p chosen=%p css=%llu ip=%pS",
		  __entry->seq, __entry->pfn, __entry->site, __entry->suspect,
		  __entry->flags_before, __entry->flags_after,
		  __entry->before, __entry->after, __entry->chosen,
		  __entry->css, (void *)__entry->ip)
);

#endif

#include <trace/define_trace.h>
