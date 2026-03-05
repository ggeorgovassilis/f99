#ifndef F99_TYPES_H
#define F99_TYPES_H

typedef unsigned short ushort; 
typedef unsigned char uchar;

// Fixed-point Q12.4 format: 12 bits integer, 4 bits fraction
// Range: -2048.0 to 2047.9375 with precision of 0.0625
//
// NOTE: This uses bitfields to expose the 4 fractional bits and the signed
// 12-bit integer portion. This assumes the compiler lays out bitfields from
// least significant bits upward (as OpenWatcom does for 16-bit targets).
union fixed12_4_t {
	short raw;
	struct {
		unsigned short frac : 4;   // unsigned fractional bits (low 4)
		signed short integer : 12; // signed integer part (high 12)
	} parts;

	// Constructors
	fixed12_4_t() : raw(0) {}
	fixed12_4_t(short rawValue) : raw(rawValue) {}
	fixed12_4_t(const fixed12_4_t &rhs) : raw(rhs.raw) {}
	fixed12_4_t(short integerPart, uchar fractionalPart4) {
		parts.frac = (unsigned short)(fractionalPart4 & 0x0F);
		parts.integer = (signed short)integerPart;
	}

	inline fixed12_4_t &operator=(const fixed12_4_t &rhs) {
		raw = rhs.raw;
		return *this;
	}

	// Exposed accessors/mutators
	inline short raw16() const { return raw; }
	inline void setRaw16(short rawValue) { raw = rawValue; }
	inline short intPart() const { return (short)parts.integer; }
	inline uchar fracPart() const { return (uchar)parts.frac; }
	inline void setParts(short integerPart, uchar fractionalPart4) {
		parts.frac = (unsigned short)(fractionalPart4 & 0x0F);
		parts.integer = (signed short)integerPart;
	}

	// Implicit conversion back to the underlying 16-bit representation.
	inline operator short() const { return raw; }

	// Operator overloading (raw operations; scaling handled by callers).
	inline fixed12_4_t &operator+=(const fixed12_4_t &rhs) {
		raw = (short)(raw + rhs.raw);
		return *this;
	}
	inline fixed12_4_t &operator-=(const fixed12_4_t &rhs) {
		raw = (short)(raw - rhs.raw);
		return *this;
	}
	inline fixed12_4_t operator-() const { return fixed12_4_t((short)-raw); }
};

// Fixed-point Q2.14 format: 2 bits integer, 14 bits fraction
// Range: -2.0 to 1.9999 with precision of 0.00006
// Used for high precision rotation matrices
//
// NOTE: This uses bitfields to expose the 14 fractional bits and the signed
// 2-bit integer portion. This assumes the compiler lays out bitfields from
// least significant bits upward (as OpenWatcom does for 16-bit targets).
union fixed2_14_t {
	short raw;
	struct {
		unsigned short frac : 14;  // unsigned fractional bits (low 14)
		signed short integer : 2;  // signed integer part (high 2)
	} parts;

	// Constructors
	fixed2_14_t() : raw(0) {}
	fixed2_14_t(short rawValue) : raw(rawValue) {}
	fixed2_14_t(const fixed2_14_t &rhs) : raw(rhs.raw) {}
	fixed2_14_t(char integerPart, ushort fractionalPart14) {
		parts.frac = (unsigned short)(fractionalPart14 & 0x3FFF);
		parts.integer = (signed short)integerPart;
	}

	inline fixed2_14_t &operator=(const fixed2_14_t &rhs) {
		raw = rhs.raw;
		return *this;
	}

	// Exposed accessors/mutators
	inline short raw16() const { return raw; }
	inline void setRaw16(short rawValue) { raw = rawValue; }
	inline char intPart() const { return (char)parts.integer; }
	inline ushort fracPart() const { return (ushort)parts.frac; }
	inline void setParts(char integerPart, ushort fractionalPart14) {
		parts.frac = (unsigned short)(fractionalPart14 & 0x3FFF);
		parts.integer = (signed short)integerPart;
	}

	// Implicit conversion back to the underlying 16-bit representation.
	inline operator short() const { return raw; }

	// Operator overloading (raw operations; scaling handled by callers).
	inline fixed2_14_t &operator+=(const fixed2_14_t &rhs) {
		raw = (short)(raw + rhs.raw);
		return *this;
	}
	inline fixed2_14_t &operator-=(const fixed2_14_t &rhs) {
		raw = (short)(raw - rhs.raw);
		return *this;
	}
	inline fixed2_14_t operator-() const { return fixed2_14_t((short)-raw); }
};

// Q28.4 fixed-point accumulator. 32-bit integer, 4 bits fraction.
// Used for high-range logic (Horizon, Clipping).
//
// NOTE: This uses bitfields to expose the 4 fractional bits and the signed
// integer portion. This assumes the compiler lays out bitfields from least
// significant bits upward (as OpenWatcom does for 16-bit targets).
union fixed28_4_t {
	long raw;
	struct {
		unsigned long frac : 4;   // unsigned fractional bits (low 4)
		signed long integer : 28; // signed integer part (high 28)
	} parts;

	// Constructors
	fixed28_4_t() : raw(0) {}
	fixed28_4_t(long rawValue) : raw(rawValue) {}
	fixed28_4_t(const fixed28_4_t &rhs) : raw(rhs.raw) {}
	fixed28_4_t(long integerPart, uchar fractionalPart) {
		parts.frac = (unsigned long)(fractionalPart & 0x0F);
		parts.integer = integerPart;
	}

	inline fixed28_4_t &operator=(const fixed28_4_t &rhs) {
		raw = rhs.raw;
		return *this;
	}

	// Exposed accessors/mutators
	inline long raw32() const { return raw; }
	inline void setRaw32(long rawValue) { raw = rawValue; }
	inline long intPart() const { return (long)parts.integer; }
	inline uchar fracPart() const { return (uchar)parts.frac; }
	inline void setParts(long integerPart, uchar fractionalPart) {
		parts.frac = (unsigned long)(fractionalPart & 0x0F);
		parts.integer = integerPart;
	}

	// Implicit conversion back to the underlying 32-bit representation.
	inline operator long() const { return raw; }

	// Operator overloading (keep operations raw, callers manage scaling).
	inline fixed28_4_t &operator+=(const fixed28_4_t &rhs) {
		raw += rhs.raw;
		return *this;
	}
	inline fixed28_4_t &operator-=(const fixed28_4_t &rhs) {
		raw -= rhs.raw;
		return *this;
	}
	inline fixed28_4_t operator-() const { return fixed28_4_t(-raw); }
};

// Q16.16 fixed-point format: 16 bits integer, 16 bits fraction.
// Used for rasterization where sub-pixel precision is needed.
//
// NOTE: Layout assumes 8086 little-endian: low word = fractional, high word = integer.
// This matches how we want to split 32-bit values for fixed-point math.
union fixed16_16_t {
	long raw;
	struct {
		ushort frac;   // unsigned fractional bits (low 16)
		short integer; // signed integer part (high 16)
	} parts;

	// Constructors
	fixed16_16_t() : raw(0) {}
	fixed16_16_t(long rawValue) : raw(rawValue) {}
	fixed16_16_t(const fixed16_16_t &rhs) : raw(rhs.raw) {}
	fixed16_16_t(short integerPart, ushort fractionalPart) {
		parts.frac = fractionalPart;
		parts.integer = integerPart;
	}

	inline fixed16_16_t &operator=(const fixed16_16_t &rhs) {
		raw = rhs.raw;
		return *this;
	}

	// Exposed accessors/mutators
	inline long raw32() const { return raw; }
	inline void setRaw32(long rawValue) { raw = rawValue; }
	inline short intPart() const { return parts.integer; }
	inline ushort fracPart() const { return parts.frac; }
	inline void setParts(short integerPart, ushort fractionalPart) {
		parts.frac = fractionalPart;
		parts.integer = integerPart;
	}

	// Implicit conversion back to the underlying 32-bit representation.
	inline operator long() const { return raw; }

	// Operator overloading (keep operations raw, callers manage scaling).
	inline fixed16_16_t &operator+=(const fixed16_16_t &rhs) {
		raw += rhs.raw;
		return *this;
	}
	inline fixed16_16_t &operator-=(const fixed16_16_t &rhs) {
		raw -= rhs.raw;
		return *this;
	}
	inline fixed16_16_t operator-() const { return fixed16_16_t(-raw); }
};

static inline fixed16_16_t operator+(fixed16_16_t a, const fixed16_16_t &b) {
	a += b;
	return a;
}

static inline fixed16_16_t operator-(fixed16_16_t a, const fixed16_16_t &b) {
	a -= b;
	return a;
}

static inline int operator==(const fixed16_16_t &a, const fixed16_16_t &b) {
	return a.raw == b.raw;
}

static inline int operator!=(const fixed16_16_t &a, const fixed16_16_t &b) {
	return a.raw != b.raw;
}

static inline int operator<(const fixed16_16_t &a, const fixed16_16_t &b) {
	return a.raw < b.raw;
}

static inline int operator>(const fixed16_16_t &a, const fixed16_16_t &b) {
	return a.raw > b.raw;
}

static inline int operator<=(const fixed16_16_t &a, const fixed16_16_t &b) {
	return a.raw <= b.raw;
}

static inline int operator>=(const fixed16_16_t &a, const fixed16_16_t &b) {
	return a.raw >= b.raw;
}

typedef ushort angle_t;

#endif // F99_TYPES_H
