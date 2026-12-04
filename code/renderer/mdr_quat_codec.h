#ifndef STEFX_MDR_QUAT_CODEC_H
#define STEFX_MDR_QUAT_CODEC_H
#include <math.h>
#include <string.h>

// Resident MDR animation layout (issue #6 memory work). Disk assets are
// unchanged. Each 24-byte compressed bone (3 translation shorts + 9 rotation
// matrix shorts, see matcomp.c) is held as 14 bytes: the same 3 translation
// shorts plus a 4-short unit quaternion. Unpacking rebuilds the 24-byte bone,
// so every reader of decoded frames sees the original layout. Translations
// and the 40-byte frame header are kept exactly; a rotation lands within a few
// quantisation steps of 1/32766 of the original (a few thousandths of a degree).
// Packing refuses a block whose bones are not rotations or exceed maxSteps.
namespace StefxMdrQuat
{
enum { FRAME_HEADER = 40, FULL_BONE = 24, PACKED_BONE = 14 };

static inline int FullStride(int bones) { return FRAME_HEADER + bones * FULL_BONE; }
static inline int PackedStride(int bones) { return FRAME_HEADER + bones * PACKED_BONE; }

static inline unsigned short ReadU16(const unsigned char *p) { return (unsigned short)(p[0] | (p[1] << 8)); }
static inline void WriteU16(unsigned char *p, unsigned int v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }

static inline int RoundToInt(float v) { return (int)floorf(v + 0.5f); }

static inline int MatrixShort(float value)
{
	// Inverse of MC_UnCompress: value = (short - 32768) / 32766.
	int v = RoundToInt(value * 32766.0f) + 32768;
	return v < 0 ? 0 : (v > 65535 ? 65535 : v);
}

static inline void QuatToMatrixShorts(const short q16[4], int out[9])
{
	float w = q16[0], x = q16[1], y = q16[2], z = q16[3];
	const float n = sqrtf(w * w + x * x + y * y + z * z);
	if (n <= 0.0f) { w = 1.0f; x = y = z = 0.0f; }
	else { w /= n; x /= n; y /= n; z /= n; }
	out[0] = MatrixShort(1.0f - 2.0f * (y * y + z * z));
	out[1] = MatrixShort(2.0f * (x * y - w * z));
	out[2] = MatrixShort(2.0f * (x * z + w * y));
	out[3] = MatrixShort(2.0f * (x * y + w * z));
	out[4] = MatrixShort(1.0f - 2.0f * (x * x + z * z));
	out[5] = MatrixShort(2.0f * (y * z - w * x));
	out[6] = MatrixShort(2.0f * (x * z - w * y));
	out[7] = MatrixShort(2.0f * (y * z + w * x));
	out[8] = MatrixShort(1.0f - 2.0f * (x * x + y * y));
}

// m: row-major 3x3 from the 9 stored shorts. Returns false if not a rotation.
static inline bool MatrixToQuat(const int shorts[9], short q16[4])
{
	float m[9], q[4];
	for (int i = 0; i < 9; ++i) m[i] = (float)(shorts[i] - 32768) / 32766.0f;
	const float det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) +
		m[2] * (m[3] * m[7] - m[4] * m[6]);
	if (det < 0.99f || det > 1.01f) return false;
	const float tr = m[0] + m[4] + m[8];
	float t;
	if (tr >= m[0] && tr >= m[4] && tr >= m[8]) {
		t = sqrtf(1.0f + tr) * 2.0f;
		q[0] = 0.25f * t; q[1] = (m[7] - m[5]) / t; q[2] = (m[2] - m[6]) / t; q[3] = (m[3] - m[1]) / t;
	} else if (m[0] >= m[4] && m[0] >= m[8]) {
		t = sqrtf(1.0f + m[0] - m[4] - m[8]) * 2.0f;
		q[0] = (m[7] - m[5]) / t; q[1] = 0.25f * t; q[2] = (m[1] + m[3]) / t; q[3] = (m[2] + m[6]) / t;
	} else if (m[4] >= m[8]) {
		t = sqrtf(1.0f + m[4] - m[0] - m[8]) * 2.0f;
		q[0] = (m[2] - m[6]) / t; q[1] = (m[1] + m[3]) / t; q[2] = 0.25f * t; q[3] = (m[5] + m[7]) / t;
	} else {
		t = sqrtf(1.0f + m[8] - m[0] - m[4]) * 2.0f;
		q[0] = (m[3] - m[1]) / t; q[1] = (m[2] + m[6]) / t; q[2] = (m[5] + m[7]) / t; q[3] = 0.25f * t;
	}
	const float n = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
	if (!(n > 0.5f)) return false;
	const float sign = q[0] < 0.0f ? -1.0f : 1.0f;
	for (int i = 0; i < 4; ++i) {
		int v = RoundToInt(sign * q[i] / n * 32767.0f);
		q16[i] = (short)(v < -32767 ? -32767 : (v > 32767 ? 32767 : v));
	}
	return true;
}

// In place: frames of FullStride(bones) become frames of PackedStride(bones).
// maxSteps < 0 skips validation. Returns false (block contents undefined) when a
// bone is not a rotation or rebuilds further than maxSteps from the original.
static bool PackBlock(unsigned char *block, int frames, int bones, int maxSteps, int *worstSteps)
{
	const int full = FullStride(bones), packed = PackedStride(bones);
	for (int f = 0; f < frames; ++f) {
		const unsigned char *src = block + f * full;
		unsigned char *dst = block + f * packed;
		memmove(dst, src, FRAME_HEADER);
		for (int b = 0; b < bones; ++b) {
			const unsigned char *s = src + FRAME_HEADER + b * FULL_BONE;
			unsigned short t[3];
			int shorts[9];
			for (int i = 0; i < 3; ++i) t[i] = ReadU16(s + i * 2);
			for (int i = 0; i < 9; ++i) shorts[i] = ReadU16(s + 6 + i * 2);
			short q16[4];
			if (!MatrixToQuat(shorts, q16)) return false;
			if (maxSteps >= 0) {
				int rebuilt[9];
				QuatToMatrixShorts(q16, rebuilt);
				for (int i = 0; i < 9; ++i) {
					const int steps = rebuilt[i] > shorts[i] ? rebuilt[i] - shorts[i] : shorts[i] - rebuilt[i];
					if (worstSteps && steps > *worstSteps) *worstSteps = steps;
					if (steps > maxSteps) return false;
				}
			}
			unsigned char *d = dst + FRAME_HEADER + b * PACKED_BONE;
			for (int i = 0; i < 3; ++i) WriteU16(d + i * 2, t[i]);
			for (int i = 0; i < 4; ++i) WriteU16(d + 6 + i * 2, (unsigned short)q16[i]);
		}
	}
	return true;
}

// One bone of one packed frame rebuilt to its 24-byte form; byte-for-byte the
// same as that bone after UnpackBlock.
static void UnpackBone(const unsigned char *packedFrame, int bone, unsigned char *full24)
{
	const unsigned char *s = packedFrame + FRAME_HEADER + bone * PACKED_BONE;
	short q16[4];
	int shorts[9];
	memcpy(full24, s, 6);
	for (int i = 0; i < 4; ++i) q16[i] = (short)ReadU16(s + 6 + i * 2);
	QuatToMatrixShorts(q16, shorts);
	for (int i = 0; i < 9; ++i) WriteU16(full24 + 6 + i * 2, (unsigned int)shorts[i]);
}

// packed and full must not overlap.
static void UnpackBlock(const unsigned char *packed, unsigned char *full, int frames, int bones)
{
	const int fullStride = FullStride(bones), packedStride = PackedStride(bones);
	for (int f = 0; f < frames; ++f) {
		const unsigned char *src = packed + f * packedStride;
		unsigned char *dst = full + f * fullStride;
		memcpy(dst, src, FRAME_HEADER);
		for (int b = 0; b < bones; ++b) {
			const unsigned char *s = src + FRAME_HEADER + b * PACKED_BONE;
			unsigned char *d = dst + FRAME_HEADER + b * FULL_BONE;
			short q16[4];
			int shorts[9];
			memcpy(d, s, 6);
			for (int i = 0; i < 4; ++i) q16[i] = (short)ReadU16(s + 6 + i * 2);
			QuatToMatrixShorts(q16, shorts);
			for (int i = 0; i < 9; ++i) WriteU16(d + 6 + i * 2, (unsigned int)shorts[i]);
		}
	}
}
}
#endif
