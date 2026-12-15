; Taken directly from RTLPlayground/firmware, crtbank.asm.
; Copyright (c) 2025 The RTLPlayground Contributors.
; ManboMux retains the executable sequence and adds explanatory comments.
; See NOTICE.md for upstream terms and the SDCC runtime comparison.
; Keep the segment declarations in linker order. HOME stays mapped across
; bank switches, including the instructions immediately after a PSBANK write.
	.area HOME    (CODE)
	.area GSINIT0 (CODE)
	.area GSINIT1 (CODE)
	.area GSINIT2 (CODE)
	.area GSINIT3 (CODE)
	.area GSINIT4 (CODE)
	.area GSINIT5 (CODE)
	.area GSINIT  (CODE)
	.area GSFINAL (CODE)
	.area CSEG    (CODE)


	.area HOME    (CODE)

; SDCC supplies the target address in R0 (low) and R1 (high), bank in R2.
; Keep the caller's bank above its return address. Stack the target address
; low byte first, then high byte, so RET transfers control to the callee.
__sdcc_banked_call::
	push	_PSBANK
	xch	a,r0
	push	a
	mov	a,r1
	push	a
	mov	a,r2
; 0x1f selects the low five bits of R2 and writes zero to PSBANK[7:5].
; The upper bits' hardware function is unknown. The second XCH restores A.
	anl	a,#0x1f
	mov	_PSBANK, a
	xch	a, r0
	ret

; The banked callee returns here. Restore the caller's mapping before
; consuming the original return address.
__sdcc_banked_ret::
	pop	_PSBANK
	ret
