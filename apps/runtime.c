/* freestanding helpers for applications */
typedef unsigned int u32; typedef unsigned long long u64; typedef long long s64;
u64 __udivdi3(u64 a, u64 b)
{
    if (!b) return 0;
    if (b >> 32 == 0) {
        u32 d = (u32)b;
        if ((a >> 32) == 0) return (u32)a / d;
        return a / d;
    }
    if (a < b) return 0;
    u64 q = 0, s = 1;
    while (b <= a && !(b & (1ULL << 63))) { b <<= 1; s <<= 1; }
    while (s) {
        if (a >= b) { a -= b; q |= s; }
        b >>= 1; s >>= 1;
    }
    return q;
}
u64 __umoddi3(u64 a, u64 b)
{
    if (!b) return 0;
    if (b >> 32 == 0) return (u32)a % (u32)b;
    if (a < b) return a;
    u64 s = 1;
    while (b <= a && !(b & (1ULL << 63))) { b <<= 1; s <<= 1; }
    while (s) {
        if (a >= b) a -= b;
        b >>= 1; s >>= 1;
    }
    return a;
}
s64 __divdi3(s64 a, s64 b)
{
    int neg = 0;
    u64 ua = a, ub = b;
    if (a < 0) { ua = -ua; neg ^= 1; }
    if (b < 0) { ub = -ub; neg ^= 1; }
    u64 q = __udivdi3(ua, ub);
    return neg ? -(s64)q : (s64)q;
}
s64 __moddi3(s64 a, s64 b)
{
    int neg = a < 0;
    u64 ua = a < 0 ? -(u64)a : (u64)a;
    u64 ub = b < 0 ? -(u64)b : (u64)b;
    u64 r = __umoddi3(ua, ub);
    return neg ? -(s64)r : (s64)r;
}
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }
char *strncpy(char *d, const char *s, unsigned int n) { unsigned int i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }
char *strcat(char *d, const char *s) { char *r = d; while (*d) d++; while ((*d++ = *s++)) {} return r; }
