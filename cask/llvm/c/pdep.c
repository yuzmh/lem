static inline u128 pdep (u128 x, u128 mask)
{
  u128 v = 0;
  for (; mask; mask &= mask - 1, x >>= 1)
    v |= x & 1 ? mask & -mask : 0;
  return v;
}
