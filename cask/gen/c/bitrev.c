static inline u128 bitrev (u128 x, u32 n)
{
  u128 v = 0;
  for (u32 i = 0; i < n; i++)
    v |= (x >> i & 1) << (n - 1 - i);
  return v;
}
