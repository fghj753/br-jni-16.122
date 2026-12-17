#pragma once
// Чистые (без системных вызовов и зависимостей от ОС) функции для "мягкого" пропуска сбойной инструкции.
// Вызываются из обработчика сигнала (game/crashlog.cpp), поэтому: без malloc, без логов, без циклов по памяти.
// Цель - после пропуска не оставить в регистрах "старый мусор" и не потерять writeback базового регистра
// (иначе цикл с LDR Rx,[Ry],#4 / POP / LDM зацикливается на одной и той же инструкции и съедает бюджет).
#include <cstdint>

namespace SoftRecover
{
inline int32_t SExt(uint32_t v, int bits)
{
	const uint32_t m = 1u << (bits - 1);
	return static_cast<int32_t>((v ^ m) - m);
}

inline unsigned PopCount(uint32_t v)
{
	unsigned n = 0;
	while (v) { v &= v - 1; n++; }
	return n;
}

// ---------------------------------------------------------------------------------------------
// AArch64. x[0..30] - регистры, sp - отдельно. Инструкция будет пропущена (pc += 4) вызывающим.
// ---------------------------------------------------------------------------------------------
inline void A64Fixup(uint32_t insn, uint64_t* x, uint64_t& sp)
{
	const unsigned rt = insn & 31u;
	const unsigned rn = (insn >> 5) & 31u;
	auto setReg = [&](unsigned r, uint64_t v) { if (r < 31u) x[r] = v; };   // 31 = xzr
	auto addBase = [&](int64_t d) {
		if (rn == 31u) sp += static_cast<uint64_t>(d);
		else x[rn] += static_cast<uint64_t>(d);
	};

	const bool v = (insn >> 26) & 1u;
	const bool bit25 = (insn >> 25) & 1u;

	// Load/store register: size 111 V 0 ...
	if (((insn >> 27) & 7u) == 7u && !bit25) {
		const bool unsignedImm = (insn >> 24) & 1u;
		if (!unsignedImm) {
			const bool b21 = (insn >> 21) & 1u;
			const unsigned b1110 = (insn >> 10) & 3u;
			if (!b21) {
				// imm9: 01 = post-index, 11 = pre-index (оба меняют базовый регистр)
				if (b1110 == 1u || b1110 == 3u) addBase(SExt((insn >> 12) & 0x1FFu, 9));
			} else if (b1110 == 0u && !v) {
				// LSE-атомики (LDADD/SWP/CAS...): Rt получает старое значение
				setReg(rt, 0);
				return;
			}
		}
		if (!v) {
			const unsigned size = insn >> 30;
			const unsigned opc = (insn >> 22) & 3u;
			const bool prefetch = (size == 3u && opc == 2u);
			if (opc != 0u && !prefetch) setReg(rt, 0);   // загрузка: не оставляем старый мусор
		}
		return;
	}

	// Load/store pair: opc 101 V 0 type L ...
	if (((insn >> 27) & 7u) == 5u && !bit25) {
		const unsigned opc = insn >> 30;
		const unsigned type = (insn >> 23) & 3u;   // 01 = post, 10 = offset, 11 = pre
		const bool load = (insn >> 22) & 1u;
		const unsigned rt2 = (insn >> 10) & 31u;
		int scale;
		if (v) scale = 4 << (opc & 3u);
		else scale = (opc == 2u) ? 8 : 4;
		if (type == 1u || type == 3u) addBase(static_cast<int64_t>(SExt((insn >> 15) & 0x7Fu, 7)) * scale);
		if (load && !v) { setReg(rt, 0); setReg(rt2, 0); }
		return;
	}

	// Load/store exclusive, ordered, CAS: size 001000 o2 L o1 Rs o0 Rt2 Rn Rt
	if (((insn >> 24) & 0x3Fu) == 0x08u) {
		const bool l = (insn >> 22) & 1u;
		const bool o2 = (insn >> 23) & 1u;
		const bool o1 = (insn >> 21) & 1u;
		const unsigned rs = (insn >> 16) & 31u;
		const unsigned rt2 = (insn >> 10) & 31u;
		if (o2 && o1) {
			setReg(rs, 0);                 // CAS/CASP: Rs получает старое значение
		} else if (l) {
			setReg(rt, 0);
			if (o1) setReg(rt2, 0);        // LDXP/LDAXP
		} else if (!o2) {
			setReg(rs, 0);                 // STXR/STLXR/STXP: статус 0 = "успешно", иначе цикл повторов вечный
		}
		return;
	}
}

// ---------------------------------------------------------------------------------------------
// ARM32. r[0..15], r[13] = sp, r[14] = lr, r[15] = pc (pc не меняем).
// Возврат: true - можно просто пропустить инструкцию; false - инструкция меняет pc (LDR pc / LDM {..pc}),
// пропускать бессмысленно, надо вернуться к вызывающему (по lr).
// ---------------------------------------------------------------------------------------------
inline bool ArmFixup(uint32_t insn, uint32_t* r)
{
	if ((insn >> 28) == 0xFu) return true;   // безусловное пространство (PLD и т.п.)

	const unsigned rn = (insn >> 16) & 15u;
	const unsigned rd = (insn >> 12) & 15u;
	const bool L = (insn >> 20) & 1u;
	const bool W = (insn >> 21) & 1u;
	const bool U = (insn >> 23) & 1u;
	const bool P = (insn >> 24) & 1u;

	// SWP / LDREX / STREX
	if ((insn & 0x0F0000F0u) == 0x01000090u) {
		if (insn & 0x00800000u) {
			if (L) {
				if (rd != 15u) r[rd] = 0;
				if (((insn >> 21) & 3u) == 1u && rd < 14u) r[rd + 1] = 0;   // LDREXD
			} else if (rd != 15u) {
				r[rd] = 0;                                                  // статус STREX = успех
			}
		} else if (rd != 15u) {
			r[rd] = 0;                                                      // SWP/SWPB
		}
		return true;
	}

	// LDRH/LDRSB/LDRSH/STRH/LDRD/STRD (bits 27:25 = 000, bit7 = 1, bit4 = 1, SH != 00)
	if ((insn & 0x0E000090u) == 0x00000090u && (insn & 0x60u) != 0u) {
		const unsigned sh = (insn >> 5) & 3u;
		uint32_t off;
		if (insn & 0x00400000u) off = ((insn >> 4) & 0xF0u) | (insn & 0xFu);
		else off = r[insn & 15u];
		if ((!P || W) && rn != 15u) r[rn] = U ? r[rn] + off : r[rn] - off;
		if (L) {
			if (rd == 15u) return false;
			r[rd] = 0;
		} else if (sh == 2u) {
			if (rd < 14u) { r[rd] = 0; r[rd + 1] = 0; }                    // LDRD
		}
		return true;
	}

	// LDR/LDRB/STR/STRB (bits 27:26 = 01)
	if (((insn >> 26) & 3u) == 1u) {
		if ((insn & 0x02000010u) == 0x02000010u) return true;                // медиа-инструкции, не наше
		const bool B = (insn >> 22) & 1u;
		(void)B;
		uint32_t off;
		if (!((insn >> 25) & 1u)) {
			off = insn & 0xFFFu;
		} else {
			const uint32_t rm = r[insn & 15u];
			const unsigned typ = (insn >> 5) & 3u;
			const unsigned sh = (insn >> 7) & 31u;
			switch (typ) {
				case 0: off = rm << sh; break;
				case 1: off = sh ? (rm >> sh) : 0u; break;
				case 2: off = sh ? static_cast<uint32_t>(static_cast<int32_t>(rm) >> sh)
				                 : static_cast<uint32_t>(static_cast<int32_t>(rm) >> 31); break;
				default: off = sh ? ((rm >> sh) | (rm << (32 - sh))) : rm; break;
			}
		}
		if ((!P || W) && rn != 15u) r[rn] = U ? r[rn] + off : r[rn] - off;
		if (L) {
			if (rd == 15u) return false;
			r[rd] = 0;
		}
		return true;
	}

	// LDM/STM/PUSH/POP (bits 27:25 = 100)
	if (((insn >> 25) & 7u) == 4u) {
		const uint32_t list = insn & 0xFFFFu;
		const unsigned n = PopCount(list);
		if (W && rn != 15u) r[rn] = U ? r[rn] + 4u * n : r[rn] - 4u * n;
		if (L) {
			if (list & 0x8000u) return false;
			for (unsigned i = 0; i < 15; i++) if (list & (1u << i)) r[i] = 0;
		}
		return true;
	}
	return true;
}

// ---------------------------------------------------------------------------------------------
// Thumb. Возврат: true - пропустить; false - инструкция меняет pc, вернуться по lr.
// ---------------------------------------------------------------------------------------------
inline bool Thumb16Fixup(uint16_t hw, uint32_t* r)
{
	const unsigned top4 = hw >> 12;
	if (top4 == 5u) {                                    // load/store, регистр-смещение
		if (((hw >> 9) & 7u) >= 3u) r[hw & 7u] = 0;
	} else if ((hw >> 13) == 3u || top4 == 8u) {         // LDR/STR/LDRB/STRB/LDRH/STRH imm5
		if ((hw >> 11) & 1u) r[hw & 7u] = 0;
	} else if (top4 == 9u) {                             // LDR/STR [sp,#imm8]
		if ((hw >> 11) & 1u) r[(hw >> 8) & 7u] = 0;
	} else if ((hw & 0xFE00u) == 0xB400u) {              // PUSH
		r[13] -= 4u * (PopCount(hw & 0xFFu) + ((hw >> 8) & 1u));
	} else if ((hw & 0xFE00u) == 0xBC00u) {              // POP
		r[13] += 4u * (PopCount(hw & 0xFFu) + ((hw >> 8) & 1u));
		if ((hw >> 8) & 1u) return false;                // POP {..., pc}
	} else if (top4 == 0xCu) {                           // LDMIA/STMIA Rn!, {list}
		const unsigned rn = (hw >> 8) & 7u;
		const uint32_t list = hw & 0xFFu;
		const bool l = (hw >> 11) & 1u;
		if (!l || !(list & (1u << rn))) r[rn] += 4u * PopCount(list);
		if (l) for (unsigned i = 0; i < 8; i++) if ((list & (1u << i)) && i != rn) r[i] = 0;
	}
	return true;
}

inline bool Thumb32Fixup(uint16_t hw1, uint16_t hw2, uint32_t* r)
{
	// Load/store single: 1111 100 S size L Rn / Rt ...
	if ((hw1 & 0xFE00u) == 0xF800u) {
		const bool l = (hw1 >> 4) & 1u;
		const unsigned rn = hw1 & 15u;
		const unsigned rt = hw2 >> 12;
		if (!(hw1 & 0x80u) && (hw2 & 0x0800u) && (hw2 & 0x0100u) && rn != 15u) {
			// imm8 с writeback (pre/post)
			const uint32_t imm8 = hw2 & 0xFFu;
			r[rn] = ((hw2 >> 9) & 1u) ? r[rn] + imm8 : r[rn] - imm8;
		}
		if (l) {
			if (rt == 15u) return false;                 // LDR pc, [...] (для байтов/полуслов - PLD, не падает)
			r[rt] = 0;
		}
		return true;
	}
	// STREX / LDREX
	if ((hw1 & 0xFFF0u) == 0xE840u) { r[(hw2 >> 8) & 15u] = 0; return true; }
	if ((hw1 & 0xFFF0u) == 0xE850u) { if ((hw2 >> 12) != 15u) r[hw2 >> 12] = 0; return true; }
	// LDRD/STRD (P=1 или W=1)
	if ((hw1 & 0xFE40u) == 0xE840u && ((hw1 & 0x0100u) || (hw1 & 0x0020u))) {
		const unsigned rn = hw1 & 15u;
		if ((hw1 & 0x0020u) && rn != 15u) {
			const uint32_t off = (hw2 & 0xFFu) * 4u;
			r[rn] = (hw1 & 0x80u) ? r[rn] + off : r[rn] - off;
		}
		if ((hw1 >> 4) & 1u) { r[hw2 >> 12] = 0; r[(hw2 >> 8) & 15u] = 0; }
		return true;
	}
	// LDM/STM/POP.W/PUSH.W: 1110 100 0 (IA=01|DB=10) 0 W L Rn
	if ((hw1 & 0xFE40u) == 0xE800u) {
		const unsigned rn = hw1 & 15u;
		const bool l = (hw1 >> 4) & 1u;
		const bool w = (hw1 >> 5) & 1u;
		const bool ia = ((hw1 >> 7) & 3u) == 1u;
		const uint32_t list = hw2 & 0xDFFFu;
		const unsigned n = PopCount(list);
		if (w && rn != 15u) r[rn] = ia ? r[rn] + 4u * n : r[rn] - 4u * n;
		if (l) {
			if (hw2 & 0x8000u) return false;
			for (unsigned i = 0; i < 14; i++) if (list & (1u << i)) r[i] = 0;
		}
		return true;
	}
	return true;
}

// Длина Thumb-инструкции по первому полуслову: 4 для 32-битных (0xE800..0xFFFF), иначе 2
inline unsigned ThumbLen(uint16_t hw1) { return ((hw1 >> 11) >= 0x1Du) ? 4u : 2u; }
}
