#include <stdint.h>

/* Soft-float comparison helpers referenced by ART's ARM interpreter assembly. */
static uint32_t ordered_f32(float value) {
  union { float f; uint32_t u; } bits;
  bits.f = value;
  return (bits.u & 0x80000000u) ? ~bits.u : (bits.u ^ 0x80000000u);
}

static uint64_t ordered_f64(double value) {
  union { double f; uint64_t u; } bits;
  bits.f = value;
  return (bits.u & UINT64_C(0x8000000000000000)) ? ~bits.u :
      (bits.u ^ UINT64_C(0x8000000000000000));
}

int __aeabi_fcmpge(float lhs, float rhs) {
  return lhs == lhs && rhs == rhs && ordered_f32(lhs) >= ordered_f32(rhs);
}

int __aeabi_fcmple(float lhs, float rhs) {
  return lhs == lhs && rhs == rhs && ordered_f32(lhs) <= ordered_f32(rhs);
}

int __aeabi_fcmpeq(float lhs, float rhs) {
  return lhs == lhs && rhs == rhs &&
      ((lhs == 0.0f && rhs == 0.0f) || ordered_f32(lhs) == ordered_f32(rhs));
}

int __aeabi_dcmpge(double lhs, double rhs) {
  return lhs == lhs && rhs == rhs && ordered_f64(lhs) >= ordered_f64(rhs);
}

int __aeabi_dcmple(double lhs, double rhs) {
  return lhs == lhs && rhs == rhs && ordered_f64(lhs) <= ordered_f64(rhs);
}

int __aeabi_dcmpeq(double lhs, double rhs) {
  return lhs == lhs && rhs == rhs &&
      ((lhs == 0.0 && rhs == 0.0) || ordered_f64(lhs) == ordered_f64(rhs));
}
