static inline u128 mulhigh (u128 a, u128 b)
{
  u64 a0 = a, a1 = a >> 64, b0 = b, b1 = b >> 64;
  u128 x = (u128) a1 * b0 + ((u128) a0 * b0 >> 64), y = (u128) a0 * b1 + (u64) x;
  return (u128) a1 * b1 + (x >> 64) + (y >> 64);
}
