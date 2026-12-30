#pragma once
// Stands in for src/modules/subghz/rf_gate.h, whose rolling-code gate decoders come from Bruce under AGPL-3.0.
// The simulator does not include them: this version has the same interface and never recognises a frame.
#include <cstdint>
#include <cstring>
#include <vector>

namespace evil {
namespace rfgate {
struct GateCode { const char* protocol; const char* preset; uint64_t key; int Bit; uint32_t serial; uint8_t btn; uint16_t cnt; int te; };
inline bool decode(const int32_t*, int, GateCode& out) { memset(&out, 0, sizeof(out)); return false; }
inline const char* name(int) { return "?"; }
inline int decoderCount() { return 0; }
}  // namespace rfgate
}  // namespace evil
