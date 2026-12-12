/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _LINUX_LRU_DIAG_H
#define _LINUX_LRU_DIAG_H

enum lru_diag_page_op {
	LRU_DIAG_ADD,
	LRU_DIAG_DEL,
	LRU_DIAG_FINAL,
	LRU_DIAG_BATCH,
};

enum lru_diag_owner_site {
	LRU_OWNER_PAGEVEC_ADD,
	LRU_OWNER_FINAL_DEL,
	LRU_OWNER_CHARGE,
	LRU_OWNER_MIGRATE,
	LRU_OWNER_UNCHARGE,
};

#if defined(CONFIG_MEMCG) && defined(CONFIG_EVENT_TRACING)
#include <linux/tracepoint.h>

struct page;
struct lruvec;

extern struct tracepoint __tracepoint_lru_diag_page;
extern struct tracepoint __tracepoint_lru_diag_owner;

static __always_inline bool lru_diag_owner_enabled(void)
{
	return static_key_false(&__tracepoint_lru_diag_owner.key);
}

void lru_diag_owner_vector(struct page *page, struct lruvec *lruvec,
			   int lru, int site, unsigned long ip);

u64 lru_diag_next_seq(void);
void lru_diag_record_page(struct page *page, struct lruvec *lruvec, int lru,
			 enum lru_diag_page_op op, unsigned long pfn,
			 unsigned long flags, unsigned long ip);

static __always_inline bool lru_diag_page_enabled(void)
{
	return static_key_false(&__tracepoint_lru_diag_page.key);
}

/* Check the tracepoint key before reading any page metadata. */
#define lru_diag_note_page(page, lruvec, lru, op)				\
	do {								\
		if (lru_diag_page_enabled())				\
			lru_diag_record_page(page, lruvec, lru, op,	\
					     page_to_pfn(page),		\
					     READ_ONCE((page)->flags),	\
					     _THIS_IP_);		\
	} while (0)
#else
#define lru_diag_note_page(page, lruvec, lru, op) do { } while (0)
#endif
#endif
