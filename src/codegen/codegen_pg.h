/* local prototype: accesses of a block with the same segment, base value and page take the first one's host address */
#ifndef PG_MIN
#    define PG_MIN 2
#endif
typedef struct { uint64_t root; uint32_t off; } pg_v;
static pg_v     pg_def[UOP_NR_MAX];
static uint32_t pg_epoch;
static uint64_t pg_h(uint64_t a, uint64_t b, uint64_t c) { a = (a ^ (b * 0x9e3779b97f4a7c15ull)) * 0xbf58476d1ce4e5b9ull; a ^= a >> 29; a = (a ^ c) * 0x94d049bb133111ebull; return a ^ (a >> 31); }
static pg_v
pg_val(ir_reg_t r)
{
    pg_v v = { 0, 0 };
    if (!ir_reg_is_invalid(r) && reg_is_native_size(r) && r.version && pg_def[reg_version[IREG_GET_REG(r.reg)][r.version].parent_uop].root)
        return pg_def[reg_version[IREG_GET_REG(r.reg)][r.version].parent_uop];
    v.root = pg_h(1000 + r.reg, r.version, pg_epoch) | 1;
    return v;
}
static struct { uint64_t seg, root; uint32_t off; int size, store, leader, last, n, open; int32_t min, max; } pg_g[UOP_NR_MAX];
static int16_t pg_of[UOP_NR_MAX];
static int32_t pg_dl[UOP_NR_MAX];
static void
codegen_pg_pass(ir_data_t *ir)
{
    static uint8_t dest[UOP_NR_MAX + 1];
    int            ng = 0, first_open = 0, busy[2] = { -1, -1 };

    pg_epoch = 1;
    memset(dest, 0, ir->wr_pos + 1);
    for (int c = 0; c < ir->wr_pos; c++)
        if ((ir->uops[c].type & UOP_TYPE_JUMP) && (ir->uops[c].jump_dest_uop >= 0) && (ir->uops[c].jump_dest_uop <= ir->wr_pos))
            dest[ir->uops[c].jump_dest_uop] = 1;
    for (int c = 0; c < ir->wr_pos; c++) {
        uop_t   *u = &ir->uops[c];
        uint32_t t = u->type & UOP_MASK;
        int      ld, st, size = 4;
        pg_v     a, b;

        u->pg_role = 0; pg_of[c] = -1; pg_def[c].root = 0;
        ld = t == (UOP_MEM_LOAD_ABS & UOP_MASK) || t == (UOP_MEM_LOAD_REG & UOP_MASK) || t == (UOP_MEM_LOAD_SINGLE & UOP_MASK) || t == (UOP_MEM_LOAD_DOUBLE & UOP_MASK);
        st = t == (UOP_MEM_STORE_ABS & UOP_MASK) || t == (UOP_MEM_STORE_REG & UOP_MASK) || t == (UOP_MEM_STORE_IMM_8 & UOP_MASK) || t == (UOP_MEM_STORE_IMM_16 & UOP_MASK) || t == (UOP_MEM_STORE_IMM_32 & UOP_MASK) || t == (UOP_MEM_STORE_SINGLE & UOP_MASK) || t == (UOP_MEM_STORE_DOUBLE & UOP_MASK);
        if (dest[c] || (u->type & UOP_TYPE_BARRIER) || ((u->type & UOP_TYPE_ORDER_BARRIER) && !ld && !st && !codegen_uop_is_lazy(u) && !(u->type & UOP_TYPE_JUMP)))
            first_open = ng;
        if (t == (UOP_MEM_LOAD_REG_EA & UOP_MASK)) first_open = ng;
        if (u->type & UOP_TYPE_BARRIER) pg_epoch++;
        if ((ld || st) && !u->is_a16) {
            int      r   = ld ? u->dest_reg_a.reg : (t == (UOP_MEM_STORE_ABS & UOP_MASK)) ? u->src_reg_b.reg : u->src_reg_c.reg, i;
            uint64_t seg = u->src_reg_a.reg | ((uint64_t) u->src_reg_a.version << 16) | ((uint64_t) pg_epoch << 32);

            switch (IREG_GET_SIZE(r)) { case IREG_SIZE_W: size = 2; break; case IREG_SIZE_B: case IREG_SIZE_BH: size = 1; break; case IREG_SIZE_D: case IREG_SIZE_Q: size = 8; break; }
            if (t == (UOP_MEM_STORE_IMM_8 & UOP_MASK)) size = 1;
            if (t == (UOP_MEM_STORE_IMM_16 & UOP_MASK)) size = 2;
            if (t == (UOP_MEM_STORE_IMM_32 & UOP_MASK) || t == (UOP_MEM_LOAD_SINGLE & UOP_MASK) || t == (UOP_MEM_STORE_SINGLE & UOP_MASK)) size = 4;
            if (t == (UOP_MEM_LOAD_ABS & UOP_MASK) || t == (UOP_MEM_STORE_ABS & UOP_MASK)) { a.root = 3; a.off = u->imm_data; }
            else { a = pg_val(u->src_reg_b); if (t == (UOP_MEM_LOAD_REG & UOP_MASK) || t == (UOP_MEM_STORE_REG & UOP_MASK)) a.off += u->imm_data; }
            for (i = first_open; i < ng; i++) {
                int32_t d = (int32_t) (a.off - pg_g[i].off);
                if (pg_g[i].seg == seg && pg_g[i].root == a.root && pg_g[i].store == st && d > -512 && d < 512 && size <= pg_g[i].size && !(d & (size - 1))) {
                    pg_g[i].n++; pg_g[i].last = c; pg_of[c] = i; pg_dl[c] = d;
                    if (d < pg_g[i].min) pg_g[i].min = d;
                    if (d + size > pg_g[i].max) pg_g[i].max = d + size;
                    break;
                }
            }
            if (i == ng) { pg_g[ng].seg = seg; pg_g[ng].root = a.root; pg_g[ng].off = a.off; pg_g[ng].size = size; pg_g[ng].store = st; pg_g[ng].leader = pg_g[ng].last = c; pg_g[ng].n = 1; pg_g[ng].min = 0; pg_g[ng].max = size; pg_of[c] = ng; pg_dl[c] = 0; ng++; }
        }
        if (!ir_reg_is_invalid(u->dest_reg_a) && reg_is_native_size(u->dest_reg_a)) {
            pg_v v;
            if (t == (UOP_MOV & UOP_MASK) && reg_is_native_size(u->src_reg_a)) v = pg_val(u->src_reg_a);
            else if (t == (UOP_MOV_IMM & UOP_MASK)) { v.root = 3; v.off = u->imm_data; }
            else if (t == (UOP_ADD_IMM & UOP_MASK)) { v = pg_val(u->src_reg_a); v.off += u->imm_data; }
            else if (t == (UOP_SUB_IMM & UOP_MASK)) { v = pg_val(u->src_reg_a); v.off -= u->imm_data; }
            else if (t == (UOP_ADD & UOP_MASK) || t == (UOP_ADD_LSHIFT & UOP_MASK)) { int sh = t == (UOP_ADD_LSHIFT & UOP_MASK) ? (int) u->imm_data : 0; a = pg_val(u->src_reg_a); b = pg_val(u->src_reg_b); v.root = pg_h(a.root, b.root, 77 + sh) | 1; v.off = a.off + (b.off << sh); }
            else { v.root = pg_h(c, 99, pg_epoch) | 1; v.off = 0; }
            pg_def[c] = v;
        }
    }
    for (int i = 0; i < ng; i++) {
        int s;
        pg_g[i].open = -1;
        if (pg_g[i].n < PG_MIN) continue;
        for (s = 0; s < 2 && busy[s] >= pg_g[i].leader; s++) ;
        if (s == 2) continue;
        busy[s] = pg_g[i].last; pg_g[i].open = s; pg_g[i].min &= ~7;
    }
    for (int c = 0; c < ir->wr_pos; c++) {
        int i = pg_of[c];
        if (i < 0 || pg_g[i].open < 0) continue;
        ir->uops[c].pg_role = (pg_g[i].leader == c) ? 1 : 2;
        ir->uops[c].pg_slot = pg_g[i].open; ir->uops[c].pg_d = pg_dl[c]; ir->uops[c].pg_min = pg_g[i].min; ir->uops[c].pg_span = pg_g[i].max - pg_g[i].min;
    }
}
