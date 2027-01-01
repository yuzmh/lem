static inline u32 ctz (u128 x, u32 n)
{
  u64 high = x >> 64, low = x;
  return low ? __builtin_ctzll (low) : high ? 64 + __builtin_ctzll (high) : n;
}
