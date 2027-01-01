static inline u32 clz (u128 x, u32 n)
{
  u64 high = x >> 64, low = x;
  return n - 128 + (high ? __builtin_clzll (high) : low ? 64 + __builtin_clzll (low) : 128);
}
