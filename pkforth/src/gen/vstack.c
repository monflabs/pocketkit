/* vstack.c - the items of the virtual stack (gen.h). Moving them between registers and
 * memory is the back end's: the instructions differ for each processor. */
#include "gen.h"

Item vs[VS_MAX];
int nvs;

int refs(int r)
{
    int i, n = 0;
    for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == r) n++;
    return n;
}

int vs_free_reg(const int *order, int n, int avoid)
{
    int i;
    for (i = 0; i < n; i++)
        if (!(avoid & (1 << order[i])) && !refs(order[i])) return order[i];
    return -1;
}

static void cond_below_top(void)
{
    Loc l = { NULL, 0, 0 };
    if (nvs && vs[nvs - 1].kind == IT_COND) diag_fatal(l, "internal: flag item below the top of the stack");
}

void vpush_reg(int r) { cond_below_top(); vs[nvs].kind = IT_REG; vs[nvs].r = r; nvs++; }
void vpush_const(Value v) { cond_below_top(); vs[nvs].kind = IT_CONST; vs[nvs].v = v; nvs++; }
void vpush_cond(const char *cc) { vs[nvs].kind = IT_COND; vs[nvs].cc = cc; nvs++; }
