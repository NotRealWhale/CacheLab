/*
 * solver.c - Cache Lab Bonus: reverse-engineer a mystery cache.
 *
 * The only thing we can do is touch addresses and look at hit/miss.  The
 * probes below recover (b, s, E, policy, write_allocate) without assuming
 * anything about the replacement policy:
 *
 *   b   the first power-of-two offset that misses leaves the block.
 *   C   capacity in blocks (C = E * S).  Loading K consecutive blocks and
 *       re-reading them hits only when no set overflowed, i.e. when K <= C;
 *       this holds for LRU, FIFO and RANDOM alike.
 *   E   addresses C blocks apart always land in the same set (C is a
 *       multiple of S), so E is the largest number of them that stays
 *       resident at the same time.
 *   S   S = C / E, s = log2 S.
 *   wa  flush, store one block, load it again: a hit means the store
 *       allocated the block.
 *   pol Fill one set, touch the oldest block, force one eviction: LRU then
 *       keeps the touched block, FIFO keeps the other one, RANDOM mixes
 *       both outcomes over repeated trials.
 */
#include "solver.h"

#define MAX_BLOCKS 8192

static const int E_VALUES[] = {1, 2, 3, 4, 5, 6, 8, 12, 16};
#define N_E_VALUES ((int)(sizeof E_VALUES / sizeof E_VALUES[0]))

static uint32_t block_addr(unsigned blocks, int b)
{
    return (uint32_t)((uint32_t)blocks << b);
}

/*
 * all_resident - load K consecutive blocks, then read them again.
 * Returns 1 when every second read hits (K <= C), 0 otherwise.
 */
static int all_resident(int k, int b)
{
    int j;

    cache_flush();
    for (j = 0; j < k; j++)
        cache_load(block_addr((unsigned)j, b));
    for (j = 0; j < k; j++) {
        if (!cache_load(block_addr((unsigned)j, b)))
            return 0;
    }
    return 1;
}

/*
 * same_set_resident - load n blocks spaced `stride` blocks apart and read
 * them again.  With stride = C all of them share one set, so a full second
 * pass hits exactly when n <= E.
 */
static int same_set_resident(int n, int stride, int b)
{
    int j;

    cache_flush();
    for (j = 0; j < n; j++)
        cache_load(block_addr((unsigned)j * (unsigned)stride, b));
    for (j = 0; j < n; j++) {
        if (!cache_load(block_addr((unsigned)j * (unsigned)stride, b)))
            return 0;
    }
    return 1;
}

/* measure_capacity - largest K such that K blocks stay resident together. */
static int measure_capacity(int b)
{
    int lo = 1, hi = MAX_BLOCKS, mid;

    if (all_resident(hi, b))
        return hi;
    while (lo < hi) {
        mid = lo + (hi - lo + 1) / 2;
        if (all_resident(mid, b))
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

/* measure_associativity - how many blocks of one set can be resident. */
static int measure_associativity(int capacity, int b)
{
    int n, best = 0;

    for (n = 1; n <= 16; n++) {
        if (!same_set_resident(n, capacity, b))
            break;
        best = n;
    }
    return best;
}

/* measure_write_allocate - does a store miss bring the block in? */
static int measure_write_allocate(int b)
{
    cache_flush();
    cache_store(block_addr(0, b));
    return cache_load(block_addr(0, b));
}

/*
 * measure_policy - fill one set, touch the first block, force one eviction,
 * then check which of the first two blocks survived.  Repeating the trial
 * separates the deterministic policies from RANDOM.
 */
static int measure_policy(int assoc, int sets, int b)
{
    const int trials = 256;
    uint32_t stride = (uint32_t)sets << b;
    int hit_first = 0, hit_second = 0;
    int t, i;

    if (assoc <= 1)
        return POLICY_LRU;

    /*
     * Two independent experiments: each one fills the set, touches block 0
     * and forces one eviction, then looks at only one of the two blocks.
     * Probing both in the same trial would let the first probe evict the
     * second before it is read.
     */
    for (t = 0; t < trials; t++) {
        cache_flush();
        for (i = 0; i < assoc; i++)
            cache_load((uint32_t)i * stride);
        cache_load(0);                              /* touch block 0      */
        cache_load((uint32_t)assoc * stride);       /* evict one line     */
        if (cache_load(0))
            hit_first++;
    }
    for (t = 0; t < trials; t++) {
        cache_flush();
        for (i = 0; i < assoc; i++)
            cache_load((uint32_t)i * stride);
        cache_load(0);
        cache_load((uint32_t)assoc * stride);
        if (cache_load(stride))
            hit_second++;
    }

    if (hit_first == trials && hit_second == 0)
        return POLICY_LRU;
    if (hit_first == 0 && hit_second == trials)
        return POLICY_FIFO;
    return POLICY_RANDOM;
}

void solve(void)
{
    int b, capacity, assoc, sets, s, policy, wa;
    int i, ok;

    /* block size: first offset that leaves the loaded block */
    b = 0;
    cache_flush();
    cache_load(0);
    for (i = 0; i < 32; i++) {
        if (!cache_load(block_addr(1u, i)))
            break;
        b = i + 1;
    }
    if (b < 3)
        b = 3;
    if (b > 7)
        b = 7;

    capacity = measure_capacity(b);
    assoc = measure_associativity(capacity, b);

    /* the measured associativity should be one of the allowed values */
    ok = 0;
    for (i = 0; i < N_E_VALUES; i++) {
        if (E_VALUES[i] == assoc) {
            ok = 1;
            break;
        }
    }
    if (!ok) {
        /* snap to the nearest allowed value that divides the capacity */
        for (i = 0; i < N_E_VALUES; i++) {
            if (capacity % E_VALUES[i] == 0)
                assoc = E_VALUES[i];
        }
    }

    sets = (assoc > 0) ? capacity / assoc : 1;
    s = 0;
    while ((1 << s) < sets && s < 9)
        s++;

    wa = measure_write_allocate(b);
    policy = measure_policy(assoc, sets, b);

    report(b, s, assoc, policy, wa);
}
