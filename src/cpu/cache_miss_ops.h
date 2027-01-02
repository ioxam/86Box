/* The memory macros of 386_common.h for the ops, which count their accesses
   while cm_on is set; included there where CM_COUNT is defined */
#include "cache_miss.h"

static __inline uint8_t cm_plain_readb(uint32_t s, uint32_t a) { return readmemb(s, a); }
static __inline void cm_plain_writeb(uint32_t s, uint32_t a, uint8_t v) { writememb(s, a, v); }
static __inline uint16_t cm_plain_readw(uint32_t s, uint32_t a) { return readmemw(s, a); }
static __inline void cm_plain_writew(uint32_t s, uint32_t a, uint16_t v) { writememw(s, a, v); }
static __inline uint32_t cm_plain_readl(uint32_t s, uint32_t a) { return readmeml(s, a); }
static __inline void cm_plain_writel(uint32_t s, uint32_t a, uint32_t v) { writememl(s, a, v); }
static __inline uint64_t cm_plain_readq(uint32_t s, uint32_t a) { return readmemq(s, a); }
static __inline void cm_plain_writeq(uint32_t s, uint32_t a, uint64_t v) { writememq(s, a, v); }
static __inline uint8_t cm_plain_readb_ea(uint32_t s, uint32_t a) { return readmemb_ea(s, a); }
static __inline void cm_plain_writeb_ea(uint32_t s, uint32_t a, uint8_t v) { writememb_ea(s, a, v); }
static __inline uint16_t cm_plain_readw_ea(uint32_t s, uint32_t a) { return readmemw_ea(s, a); }
static __inline void cm_plain_writew_ea(uint32_t s, uint32_t a, uint16_t v) { writememw_ea(s, a, v); }
static __inline uint32_t cm_plain_readl_ea(uint32_t s, uint32_t a) { return readmeml_ea(s, a); }
static __inline void cm_plain_writel_ea(uint32_t s, uint32_t a, uint32_t v) { writememl_ea(s, a, v); }
static __inline uint8_t cm_plain_readb_n(uint32_t s, uint32_t a, uint32_t b) { return readmemb_n(s, a, b); }
static __inline void cm_plain_writeb_n(uint32_t s, uint32_t a, uint32_t b, uint8_t v) { writememb_n(s, a, b, v); }
static __inline uint16_t cm_plain_readw_n(uint32_t s, uint32_t a, uint32_t *b) { return readmemw_n(s, a, b); }
static __inline void cm_plain_writew_n(uint32_t s, uint32_t a, uint32_t *b, uint16_t v) { writememw_n(s, a, b, v); }
static __inline uint32_t cm_plain_readl_n(uint32_t s, uint32_t a, uint32_t *b) { return readmeml_n(s, a, b); }
static __inline void cm_plain_writel_n(uint32_t s, uint32_t a, uint32_t *b, uint32_t v) { writememl_n(s, a, b, v); }
static __inline uint8_t cm_plain_readb_n2(uint32_t s, uint32_t a, uint32_t b) { return readmemb_n2(s, a, b); }
static __inline uint16_t cm_plain_readw_n2(uint32_t s, uint32_t a, uint32_t *b) { return readmemw_n2(s, a, b); }
static __inline uint32_t cm_plain_readl_n2(uint32_t s, uint32_t a, uint32_t *b) { return readmeml_n2(s, a, b); }

#ifndef CM_PLAIN
#    undef readmemb
#    define readmemb(s, a) (cm_on ? cm_readb(s, a) : cm_plain_readb(s, a))
#    undef writememb
#    define writememb(s, a, v) (cm_on ? cm_writeb(s, a, v) : cm_plain_writeb(s, a, v))
#    undef readmemw
#    define readmemw(s, a) (cm_on ? cm_readw(s, a) : cm_plain_readw(s, a))
#    undef writememw
#    define writememw(s, a, v) (cm_on ? cm_writew(s, a, v) : cm_plain_writew(s, a, v))
#    undef readmeml
#    define readmeml(s, a) (cm_on ? cm_readl(s, a) : cm_plain_readl(s, a))
#    undef writememl
#    define writememl(s, a, v) (cm_on ? cm_writel(s, a, v) : cm_plain_writel(s, a, v))
#    undef readmemq
#    define readmemq(s, a) (cm_on ? cm_readq(s, a) : cm_plain_readq(s, a))
#    undef writememq
#    define writememq(s, a, v) (cm_on ? cm_writeq(s, a, v) : cm_plain_writeq(s, a, v))
#    undef readmemb_ea
#    define readmemb_ea(s, a) (cm_on ? cm_readb_ea(s, a) : cm_plain_readb_ea(s, a))
#    undef writememb_ea
#    define writememb_ea(s, a, v) (cm_on ? cm_writeb_ea(s, a, v) : cm_plain_writeb_ea(s, a, v))
#    undef readmemw_ea
#    define readmemw_ea(s, a) (cm_on ? cm_readw_ea(s, a) : cm_plain_readw_ea(s, a))
#    undef writememw_ea
#    define writememw_ea(s, a, v) (cm_on ? cm_writew_ea(s, a, v) : cm_plain_writew_ea(s, a, v))
#    undef readmeml_ea
#    define readmeml_ea(s, a) (cm_on ? cm_readl_ea(s, a) : cm_plain_readl_ea(s, a))
#    undef writememl_ea
#    define writememl_ea(s, a, v) (cm_on ? cm_writel_ea(s, a, v) : cm_plain_writel_ea(s, a, v))
#    undef readmemb_n
#    define readmemb_n(s, a, b) (cm_on ? cm_readb_n(s, a, b) : cm_plain_readb_n(s, a, b))
#    undef writememb_n
#    define writememb_n(s, a, b, v) (cm_on ? cm_writeb_n(s, a, b, v) : cm_plain_writeb_n(s, a, b, v))
#    undef readmemw_n
#    define readmemw_n(s, a, b) (cm_on ? cm_readw_n(s, a, b) : cm_plain_readw_n(s, a, b))
#    undef writememw_n
#    define writememw_n(s, a, b, v) (cm_on ? cm_writew_n(s, a, b, v) : cm_plain_writew_n(s, a, b, v))
#    undef readmeml_n
#    define readmeml_n(s, a, b) (cm_on ? cm_readl_n(s, a, b) : cm_plain_readl_n(s, a, b))
#    undef writememl_n
#    define writememl_n(s, a, b, v) (cm_on ? cm_writel_n(s, a, b, v) : cm_plain_writel_n(s, a, b, v))
#    undef readmemb_n2
#    define readmemb_n2(s, a, b) (cm_on ? cm_readb_n2(s, a, b) : cm_plain_readb_n2(s, a, b))
#    undef readmemw_n2
#    define readmemw_n2(s, a, b) (cm_on ? cm_readw_n2(s, a, b) : cm_plain_readw_n2(s, a, b))
#    undef readmeml_n2
#    define readmeml_n2(s, a, b) (cm_on ? cm_readl_n2(s, a, b) : cm_plain_readl_n2(s, a, b))
#endif
