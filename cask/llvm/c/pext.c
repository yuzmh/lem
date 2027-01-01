static inline u128 pext (u128 x, u128 mask)
{
  u128 v = 0;
  for (u32 k = 0; mask; mask &= mask - 1, k++)
    v |= (u128) ((x & mask & -mask) != 0) << k;
  return v;
}
