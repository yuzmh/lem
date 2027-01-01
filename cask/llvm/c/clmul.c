static inline u128 clmul (u128 a, u128 b)
{
  u128 v = 0;
  for (; b; b >>= 1, a <<= 1)
    v ^= b & 1 ? a : 0;
  return v;
}
