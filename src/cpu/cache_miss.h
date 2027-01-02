/* A price for the cache misses of the Pentium MMX: trial only (exp/h10-trial).
   One byte stands for each 32-byte line of RAM and says which cache holds it;
   compiled loads and stores test it and call C when the line is not there. */
#ifndef CACHE_MISS_H
#define CACHE_MISS_H

enum {
    CM_DATA    = 1, /* in the data cache */
    CM_CHANGED = 2, /* and written there */
    CM_CODE    = 4  /* in the code cache */
};

#define CM_CODE_LINES 19 /* at most, for one block */

extern int     cpu_cache_miss; /* the setting of the configuration */
extern int     cm_on;          /* it is set, and the CPU is the one it is for */
extern int     cm_log;         /* counts go to the file BX_CM_LOG */
extern int     cm_plant;       /* planted mistakes, for the checks */
extern uint8_t cm_line[];

extern uint32_t cm_block_line[CM_CODE_LINES]; /* of the block being compiled */
extern int      cm_block_lines;

extern int     cm_ready;       /* the routines for it are built */

extern void cm_settings(void); /* as the program starts */
extern void cm_setup(void); /* after the CPU, the RAM or a reset */
extern void cm_rdtsc(void);

/* An access that is done: size bytes at the linear address a, when before
   cycles were left. Counts nothing if it faulted. */
extern void cm_after(uint32_t a, int size, int write, int32_t before);
/* From compiled code. host: where the line lies in this PC's memory */
extern void cm_read_miss(uintptr_t host, int owed);
extern void cm_write_miss(uintptr_t host, int owed);
extern void cm_code_miss(uint32_t line);

/* The interpreter: before each instruction, and as its loops start */
extern void cm_instruction(uint32_t a);
extern void cm_interpreter(void);
/* The recompiler: as a block starts, and for each instruction put in it */
extern void cm_block_start(void);
extern void cm_block_instruction(uint32_t a, uint8_t op, uint32_t rest);

extern uint8_t  cm_readb(uint32_t s, uint32_t a);
extern uint16_t cm_readw(uint32_t s, uint32_t a);
extern uint32_t cm_readl(uint32_t s, uint32_t a);
extern uint64_t cm_readq(uint32_t s, uint32_t a);
extern uint8_t  cm_readb_ea(uint32_t s, uint32_t a);
extern uint16_t cm_readw_ea(uint32_t s, uint32_t a);
extern uint32_t cm_readl_ea(uint32_t s, uint32_t a);
extern void     cm_writeb(uint32_t s, uint32_t a, uint8_t v);
extern void     cm_writew(uint32_t s, uint32_t a, uint16_t v);
extern void     cm_writel(uint32_t s, uint32_t a, uint32_t v);
extern void     cm_writeq(uint32_t s, uint32_t a, uint64_t v);
extern void     cm_writeb_ea(uint32_t s, uint32_t a, uint8_t v);
extern void     cm_writew_ea(uint32_t s, uint32_t a, uint16_t v);
extern void     cm_writel_ea(uint32_t s, uint32_t a, uint32_t v);
extern uint8_t  cm_readb_n(uint32_t s, uint32_t a, uint32_t b);
extern uint16_t cm_readw_n(uint32_t s, uint32_t a, uint32_t *b);
extern uint32_t cm_readl_n(uint32_t s, uint32_t a, uint32_t *b);
extern uint8_t  cm_readb_n2(uint32_t s, uint32_t a, uint32_t b);
extern uint16_t cm_readw_n2(uint32_t s, uint32_t a, uint32_t *b);
extern uint32_t cm_readl_n2(uint32_t s, uint32_t a, uint32_t *b);
extern void     cm_writeb_n(uint32_t s, uint32_t a, uint32_t b, uint8_t v);
extern void     cm_writew_n(uint32_t s, uint32_t a, uint32_t *b, uint16_t v);
extern void     cm_writel_n(uint32_t s, uint32_t a, uint32_t *b, uint32_t v);

#endif
