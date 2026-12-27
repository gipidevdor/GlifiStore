	.build_version macos, 27, 2	sdk_version 27, 2
	.section	__TEXT,__text,regular,pure_instructions
	.globl	__Z21platform_size_witnessRKN10glifistore3vfs6detail10NativeFileE ; -- Begin function _Z21platform_size_witnessRKN10glifistore3vfs6detail10NativeFileE
	.p2align	2
__Z21platform_size_witnessRKN10glifistore3vfs6detail10NativeFileE: ; @_Z21platform_size_witnessRKN10glifistore3vfs6detail10NativeFileE
	.cfi_startproc
; %bb.0:
	b	__ZNK10glifistore8platform6detail9PosixFile4sizeEv
	.cfi_endproc
                                        ; -- End function
	.globl	__ZNK10glifistore8platform6detail9PosixFile4sizeEv ; -- Begin function _ZNK10glifistore8platform6detail9PosixFile4sizeEv
	.weak_def_can_be_hidden	__ZNK10glifistore8platform6detail9PosixFile4sizeEv
	.p2align	2
__ZNK10glifistore8platform6detail9PosixFile4sizeEv: ; @_ZNK10glifistore8platform6detail9PosixFile4sizeEv
Lfunc_begin0:
	.cfi_startproc
	.cfi_personality 155, ___gxx_personality_v0
	.cfi_lsda 16, Lexception0
; %bb.0:
	sub	sp, sp, #272
	stp	x20, x19, [sp, #240]            ; 16-byte Folded Spill
	stp	x29, x30, [sp, #256]            ; 16-byte Folded Spill
	add	x29, sp, #256
	.cfi_def_cfa w29, 16
	.cfi_offset w30, -8
	.cfi_offset w29, -16
	.cfi_offset w19, -24
	.cfi_offset w20, -32
	mov	x19, x8
Lloh0:
	adrp	x8, ___stack_chk_guard@GOTPAGE
Lloh1:
	ldr	x8, [x8, ___stack_chk_guard@GOTPAGEOFF]
Lloh2:
	ldr	x8, [x8]
	stur	x8, [x29, #-24]
	movi.2d	v0, #0000000000000000
	stp	q0, q0, [sp, #176]
	stp	q0, q0, [sp, #144]
	stp	q0, q0, [sp, #112]
	stp	q0, q0, [sp, #80]
	str	q0, [sp, #64]
	ldr	w0, [x0]
Ltmp0:
	add	x1, sp, #64
	bl	_fstat
Ltmp1:
; %bb.1:
	cbz	w0, LBB1_5
; %bb.2:
	mov	w8, #18                         ; =0x12
	strb	w8, [sp, #23]
	mov	w8, #25964                      ; =0x656c
	strh	w8, [sp, #16]
Lloh3:
	adrp	x8, l_.str@PAGE
Lloh4:
	add	x8, x8, l_.str@PAGEOFF
Lloh5:
	ldr	q0, [x8]
	str	q0, [sp]
	strb	wzr, [sp, #18]
Ltmp2:
	add	x8, sp, #24
	mov	x0, sp
	bl	__ZN10glifistore8platform6detail8io_errorENSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE
Ltmp3:
; %bb.3:
	sub	x8, x29, #40
	ldr	w9, [sp, #24]
	ldp	x10, x11, [sp, #32]
	stur	x11, [x29, #-40]
	ldur	x11, [sp, #47]
	stur	x11, [x8, #7]
	ldrb	w11, [sp, #55]
	stp	xzr, xzr, [sp, #40]
	str	xzr, [sp, #32]
	ldr	x12, [sp, #56]
	str	w9, [x19]
	ldur	x9, [x29, #-40]
	ldur	x8, [x8, #7]
	stur	x8, [x19, #23]
	stp	x10, x9, [x19, #8]
	strb	w11, [x19, #31]
	str	x12, [x19, #32]
	strb	wzr, [x19, #40]
	ldrsb	w8, [sp, #23]
	tbz	w8, #31, LBB1_7
; %bb.4:
	ldr	x0, [sp]
	bl	__ZdlPv
	ldur	x8, [x29, #-24]
Lloh6:
	adrp	x9, ___stack_chk_guard@GOTPAGE
Lloh7:
	ldr	x9, [x9, ___stack_chk_guard@GOTPAGEOFF]
Lloh8:
	ldr	x9, [x9]
	cmp	x9, x8
	b.eq	LBB1_8
	b	LBB1_11
LBB1_5:
	ldr	x8, [sp, #160]
	tbnz	x8, #63, LBB1_9
; %bb.6:
	str	x8, [x19]
	mov	w8, #1                          ; =0x1
	strb	w8, [x19, #40]
LBB1_7:
	ldur	x8, [x29, #-24]
Lloh9:
	adrp	x9, ___stack_chk_guard@GOTPAGE
Lloh10:
	ldr	x9, [x9, ___stack_chk_guard@GOTPAGEOFF]
Lloh11:
	ldr	x9, [x9]
	cmp	x9, x8
	b.ne	LBB1_11
LBB1_8:
	ldp	x29, x30, [sp, #256]            ; 16-byte Folded Reload
	ldp	x20, x19, [sp, #240]            ; 16-byte Folded Reload
	add	sp, sp, #272
	ret
LBB1_9:
Ltmp5:
	mov	w0, #32                         ; =0x20
	bl	__Znwm
Ltmp6:
; %bb.10:
Lloh12:
	adrp	x8, l_.str.1@PAGE
Lloh13:
	add	x8, x8, l_.str.1@PAGEOFF
	ldr	q0, [x8]
	str	q0, [x0]
	ldur	q0, [x8, #11]
	stur	q0, [x0, #11]
	strb	wzr, [x0, #27]
	mov	w8, #6                          ; =0x6
	str	w8, [x19]
	mov	w8, #27                         ; =0x1b
	stp	x0, x8, [x19, #8]
	mov	x8, #32                         ; =0x20
	movk	x8, #32768, lsl #48
	stp	x8, xzr, [x19, #24]
	strb	wzr, [x19, #40]
	ldur	x8, [x29, #-24]
Lloh14:
	adrp	x9, ___stack_chk_guard@GOTPAGE
Lloh15:
	ldr	x9, [x9, ___stack_chk_guard@GOTPAGEOFF]
Lloh16:
	ldr	x9, [x9]
	cmp	x9, x8
	b.eq	LBB1_8
LBB1_11:
	bl	___stack_chk_fail
LBB1_12:
Ltmp4:
	mov	x19, x0
	ldrsb	w8, [sp, #23]
	tbz	w8, #31, LBB1_15
; %bb.13:
	ldr	x0, [sp]
	bl	__ZdlPv
	mov	x0, x19
	bl	__Unwind_Resume
LBB1_14:
Ltmp7:
	mov	x19, x0
LBB1_15:
	mov	x0, x19
	bl	__Unwind_Resume
	.loh AdrpLdrGotLdr	Lloh0, Lloh1, Lloh2
	.loh AdrpAddLdr	Lloh3, Lloh4, Lloh5
	.loh AdrpLdrGotLdr	Lloh6, Lloh7, Lloh8
	.loh AdrpLdrGotLdr	Lloh9, Lloh10, Lloh11
	.loh AdrpLdrGotLdr	Lloh14, Lloh15, Lloh16
	.loh AdrpAdd	Lloh12, Lloh13
Lfunc_end0:
	.cfi_endproc
	.section	__TEXT,__gcc_except_tab
	.p2align	2, 0x0
GCC_except_table1:
Lexception0:
	.byte	255                             ; @LPStart Encoding = omit
	.byte	255                             ; @TType Encoding = omit
	.byte	1                               ; Call site Encoding = uleb128
	.uleb128 Lcst_end0-Lcst_begin0
Lcst_begin0:
	.uleb128 Ltmp0-Lfunc_begin0             ; >> Call Site 1 <<
	.uleb128 Ltmp1-Ltmp0                    ;   Call between Ltmp0 and Ltmp1
	.uleb128 Ltmp7-Lfunc_begin0             ;     jumps to Ltmp7
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp2-Lfunc_begin0             ; >> Call Site 2 <<
	.uleb128 Ltmp3-Ltmp2                    ;   Call between Ltmp2 and Ltmp3
	.uleb128 Ltmp4-Lfunc_begin0             ;     jumps to Ltmp4
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp5-Lfunc_begin0             ; >> Call Site 3 <<
	.uleb128 Ltmp6-Ltmp5                    ;   Call between Ltmp5 and Ltmp6
	.uleb128 Ltmp7-Lfunc_begin0             ;     jumps to Ltmp7
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp6-Lfunc_begin0             ; >> Call Site 4 <<
	.uleb128 Lfunc_end0-Ltmp6               ;   Call between Ltmp6 and Lfunc_end0
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
Lcst_end0:
	.p2align	2, 0x0
                                        ; -- End function
	.section	__TEXT,__text,regular,pure_instructions
	.globl	__ZN10glifistore8platform6detail8io_errorENSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE ; -- Begin function _ZN10glifistore8platform6detail8io_errorENSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE
	.weak_def_can_be_hidden	__ZN10glifistore8platform6detail8io_errorENSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE
	.p2align	2
__ZN10glifistore8platform6detail8io_errorENSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE: ; @_ZN10glifistore8platform6detail8io_errorENSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE
Lfunc_begin1:
	.cfi_startproc
	.cfi_personality 155, ___gxx_personality_v0
	.cfi_lsda 16, Lexception1
; %bb.0:
	sub	sp, sp, #128
	stp	x26, x25, [sp, #48]             ; 16-byte Folded Spill
	stp	x24, x23, [sp, #64]             ; 16-byte Folded Spill
	stp	x22, x21, [sp, #80]             ; 16-byte Folded Spill
	stp	x20, x19, [sp, #96]             ; 16-byte Folded Spill
	stp	x29, x30, [sp, #112]            ; 16-byte Folded Spill
	add	x29, sp, #112
	.cfi_def_cfa w29, 16
	.cfi_offset w30, -8
	.cfi_offset w29, -16
	.cfi_offset w19, -24
	.cfi_offset w20, -32
	.cfi_offset w21, -40
	.cfi_offset w22, -48
	.cfi_offset w23, -56
	.cfi_offset w24, -64
	.cfi_offset w25, -72
	.cfi_offset w26, -80
	mov	x20, x0
	mov	x19, x8
Lloh17:
	adrp	x8, ___stack_chk_guard@GOTPAGE
Lloh18:
	ldr	x8, [x8, ___stack_chk_guard@GOTPAGEOFF]
Lloh19:
	ldr	x8, [x8]
	str	x8, [sp, #40]
	ldrb	w9, [x0, #23]
	sxtb	w8, w9
	ldp	x11, x10, [x0, #8]
	and	x10, x10, #0x7fffffffffffffff
	sub	x10, x10, #1
	cmp	w8, #0
	mov	w12, #22                        ; =0x16
	csel	x1, x10, x12, lt
	csel	x3, x11, x9, lt
	sub	x9, x1, x3
	cmp	x9, #1
	b.hi	LBB2_2
; %bb.1:
	sub	x8, x3, x1
Lloh20:
	adrp	x7, l_.str.2@PAGE
Lloh21:
	add	x7, x7, l_.str.2@PAGEOFF
	add	x2, x8, #2
	mov	x0, x20
	mov	x4, x3
	mov	x5, #0                          ; =0x0
	mov	w6, #2                          ; =0x2
	bl	__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE21__grow_by_and_replaceEmmmmmmPKc
	b	LBB2_6
LBB2_2:
	ldr	x9, [x20]
	cmp	w8, #0
	csel	x8, x9, x20, lt
	mov	w9, #8250                       ; =0x203a
	strh	w9, [x8, x3]
	add	x9, x3, #2
	ldrsb	w10, [x20, #23]
	tbnz	w10, #31, LBB2_4
; %bb.3:
	and	w10, w9, #0x7f
	strb	w10, [x20, #23]
	b	LBB2_5
LBB2_4:
	str	x9, [x20, #8]
LBB2_5:
	strb	wzr, [x8, x9]
LBB2_6:
	ldr	q0, [x20]
	str	q0, [sp]
	ldr	x8, [x20, #16]
	str	x8, [sp, #16]
	stp	xzr, xzr, [x20, #8]
	str	xzr, [x20]
Ltmp8:
	bl	___error
Ltmp9:
; %bb.7:
	ldr	w0, [x0]
Ltmp10:
	bl	_strerror
Ltmp11:
; %bb.8:
	mov	x20, x0
	bl	_strlen
	mov	x21, x0
	ldrb	w10, [sp, #23]
	sxtb	w25, w10
	ldp	x11, x9, [sp, #8]
	and	x8, x9, #0x7fffffffffffffff
	sub	x8, x8, #1
	cmp	w25, #0
	mov	w12, #22                        ; =0x16
	csel	x12, x8, x12, lt
	csel	x22, x11, x10, lt
	sub	x10, x12, x22
	cmp	x10, x0
	b.hs	LBB2_12
; %bb.9:
	mov	x9, #-9                         ; =0xfffffffffffffff7
	movk	x9, #32767, lsl #48
	add	x26, x22, x21
	cmp	x26, x9
	b.hs	LBB2_32
; %bb.10:
	tbnz	w25, #31, LBB2_16
; %bb.11:
	mov	w8, #22                         ; =0x16
	b	LBB2_19
LBB2_12:
	ldr	x23, [sp]
	cbz	x21, LBB2_15
; %bb.13:
	cmp	w25, #0
	mov	x8, sp
	csel	x23, x23, x8, lt
	add	x0, x23, x22
	mov	x1, x20
	mov	x2, x21
	bl	_memmove
	add	x8, x22, x21
	ldrsb	w9, [sp, #23]
	tbnz	w9, #31, LBB2_27
; %bb.14:
	and	w9, w8, #0x7f
	strb	w9, [sp, #23]
	b	LBB2_28
LBB2_15:
	lsr	x8, x9, #56
                                        ; kill: def $w8 killed $w8 killed $x8 def $x8
	b	LBB2_29
LBB2_16:
	mov	x9, #-12                        ; =0xfffffffffffffff4
	movk	x9, #16383, lsl #48
	cmp	x8, x9
	b.lo	LBB2_19
; %bb.17:
	mov	x24, #9223372036854775800       ; =0x7ffffffffffffff8
Ltmp14:
	mov	x0, #9223372036854775800        ; =0x7ffffffffffffff8
	bl	__Znwm
Ltmp15:
; %bb.18:
	mov	x23, x0
	b	LBB2_26
LBB2_19:
	lsl	x8, x8, #1
	cmp	x26, x8
	csel	x8, x26, x8, hi
	and	x8, x8, #0x7ffffffffffffff8
	add	x8, x8, #8
	mov	w9, #25                         ; =0x19
	cmp	x8, #24
	csel	x24, x9, x8, eq
Ltmp12:
	mov	x0, x24
	bl	__Znwm
Ltmp13:
; %bb.20:
	mov	x23, x0
	tbnz	w25, #31, LBB2_26
; %bb.21:
	mov	x1, sp
	cbz	x22, LBB2_23
LBB2_22:
	mov	x0, x23
	mov	x2, x22
	bl	_memmove
LBB2_23:
	add	x0, x23, x22
	mov	x1, x20
	mov	x2, x21
	bl	_memmove
	strb	wzr, [x23, x26]
	tbz	w25, #31, LBB2_25
; %bb.24:
	ldr	x0, [sp]
	bl	__ZdlPv
LBB2_25:
	orr	x8, x24, #0x8000000000000000
	stp	x26, x8, [sp, #8]
	lsr	x8, x8, #56
	b	LBB2_29
LBB2_26:
	ldr	x1, [sp]
	cbnz	x22, LBB2_22
	b	LBB2_23
LBB2_27:
	str	x8, [sp, #8]
LBB2_28:
	strb	wzr, [x23, x8]
	ldr	x23, [sp]
	ldrb	w8, [sp, #23]
LBB2_29:
	mov	x9, sp
	orr	x9, x9, #0x8
	ldr	x10, [x9]
	str	x10, [sp, #24]
	ldur	x9, [x9, #7]
	stur	x9, [sp, #31]
	mov	w9, #5                          ; =0x5
	str	w9, [x19]
	ldr	x9, [sp, #24]
	stp	x23, x9, [x19, #8]
	ldur	x9, [sp, #31]
	stur	x9, [x19, #23]
	strb	w8, [x19, #31]
	str	xzr, [x19, #32]
	ldr	x8, [sp, #40]
Lloh22:
	adrp	x9, ___stack_chk_guard@GOTPAGE
Lloh23:
	ldr	x9, [x9, ___stack_chk_guard@GOTPAGEOFF]
Lloh24:
	ldr	x9, [x9]
	cmp	x9, x8
	b.ne	LBB2_31
; %bb.30:
	ldp	x29, x30, [sp, #112]            ; 16-byte Folded Reload
	ldp	x20, x19, [sp, #96]             ; 16-byte Folded Reload
	ldp	x22, x21, [sp, #80]             ; 16-byte Folded Reload
	ldp	x24, x23, [sp, #64]             ; 16-byte Folded Reload
	ldp	x26, x25, [sp, #48]             ; 16-byte Folded Reload
	add	sp, sp, #128
	ret
LBB2_31:
	bl	___stack_chk_fail
LBB2_32:
Ltmp16:
	bl	__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE20__throw_length_errorB9nqe220106Ev
Ltmp17:
; %bb.33:
	brk	#0x1
LBB2_34:
Ltmp18:
	mov	x19, x0
	ldrsb	w8, [sp, #23]
	tbz	w8, #31, LBB2_36
; %bb.35:
	ldr	x0, [sp]
	bl	__ZdlPv
LBB2_36:
	mov	x0, x19
	bl	__Unwind_Resume
	.loh AdrpLdrGotLdr	Lloh17, Lloh18, Lloh19
	.loh AdrpAdd	Lloh20, Lloh21
	.loh AdrpLdrGotLdr	Lloh22, Lloh23, Lloh24
Lfunc_end1:
	.cfi_endproc
	.section	__TEXT,__gcc_except_tab
	.p2align	2, 0x0
GCC_except_table2:
Lexception1:
	.byte	255                             ; @LPStart Encoding = omit
	.byte	255                             ; @TType Encoding = omit
	.byte	1                               ; Call site Encoding = uleb128
	.uleb128 Lcst_end1-Lcst_begin1
Lcst_begin1:
	.uleb128 Lfunc_begin1-Lfunc_begin1      ; >> Call Site 1 <<
	.uleb128 Ltmp8-Lfunc_begin1             ;   Call between Lfunc_begin1 and Ltmp8
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp8-Lfunc_begin1             ; >> Call Site 2 <<
	.uleb128 Ltmp11-Ltmp8                   ;   Call between Ltmp8 and Ltmp11
	.uleb128 Ltmp18-Lfunc_begin1            ;     jumps to Ltmp18
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp11-Lfunc_begin1            ; >> Call Site 3 <<
	.uleb128 Ltmp14-Ltmp11                  ;   Call between Ltmp11 and Ltmp14
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp14-Lfunc_begin1            ; >> Call Site 4 <<
	.uleb128 Ltmp13-Ltmp14                  ;   Call between Ltmp14 and Ltmp13
	.uleb128 Ltmp18-Lfunc_begin1            ;     jumps to Ltmp18
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp13-Lfunc_begin1            ; >> Call Site 5 <<
	.uleb128 Ltmp16-Ltmp13                  ;   Call between Ltmp13 and Ltmp16
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp16-Lfunc_begin1            ; >> Call Site 6 <<
	.uleb128 Ltmp17-Ltmp16                  ;   Call between Ltmp16 and Ltmp17
	.uleb128 Ltmp18-Lfunc_begin1            ;     jumps to Ltmp18
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp17-Lfunc_begin1            ; >> Call Site 7 <<
	.uleb128 Lfunc_end1-Ltmp17              ;   Call between Ltmp17 and Lfunc_end1
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
Lcst_end1:
	.p2align	2, 0x0
                                        ; -- End function
	.section	__TEXT,__text,regular,pure_instructions
	.private_extern	__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE20__throw_length_errorB9nqe220106Ev ; -- Begin function _ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE20__throw_length_errorB9nqe220106Ev
	.globl	__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE20__throw_length_errorB9nqe220106Ev
	.weak_def_can_be_hidden	__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE20__throw_length_errorB9nqe220106Ev
	.p2align	2
__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE20__throw_length_errorB9nqe220106Ev: ; @_ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE20__throw_length_errorB9nqe220106Ev
	.cfi_startproc
; %bb.0:
	stp	x29, x30, [sp, #-16]!           ; 16-byte Folded Spill
	mov	x29, sp
	.cfi_def_cfa w29, 16
	.cfi_offset w30, -8
	.cfi_offset w29, -16
Lloh25:
	adrp	x0, l_.str.3@PAGE
Lloh26:
	add	x0, x0, l_.str.3@PAGEOFF
	bl	__ZNSt3__120__throw_length_errorB9nqe220106EPKc
	.loh AdrpAdd	Lloh25, Lloh26
	.cfi_endproc
                                        ; -- End function
	.private_extern	__ZNSt3__120__throw_length_errorB9nqe220106EPKc ; -- Begin function _ZNSt3__120__throw_length_errorB9nqe220106EPKc
	.globl	__ZNSt3__120__throw_length_errorB9nqe220106EPKc
	.weak_def_can_be_hidden	__ZNSt3__120__throw_length_errorB9nqe220106EPKc
	.p2align	2
__ZNSt3__120__throw_length_errorB9nqe220106EPKc: ; @_ZNSt3__120__throw_length_errorB9nqe220106EPKc
Lfunc_begin2:
	.cfi_startproc
	.cfi_personality 155, ___gxx_personality_v0
	.cfi_lsda 16, Lexception2
; %bb.0:
	stp	x20, x19, [sp, #-32]!           ; 16-byte Folded Spill
	stp	x29, x30, [sp, #16]             ; 16-byte Folded Spill
	add	x29, sp, #16
	.cfi_def_cfa w29, 16
	.cfi_offset w30, -8
	.cfi_offset w29, -16
	.cfi_offset w19, -24
	.cfi_offset w20, -32
	mov	x20, x0
	mov	w0, #16                         ; =0x10
	bl	___cxa_allocate_exception
	mov	x19, x0
Ltmp19:
	mov	x1, x20
	bl	__ZNSt12length_errorC1B9nqe220106EPKc
Ltmp20:
; %bb.1:
Lloh27:
	adrp	x1, __ZTISt12length_error@GOTPAGE
Lloh28:
	ldr	x1, [x1, __ZTISt12length_error@GOTPAGEOFF]
Lloh29:
	adrp	x2, __ZNSt12length_errorD1Ev@GOTPAGE
Lloh30:
	ldr	x2, [x2, __ZNSt12length_errorD1Ev@GOTPAGEOFF]
	mov	x0, x19
	bl	___cxa_throw
LBB4_2:
Ltmp21:
	mov	x20, x0
	mov	x0, x19
	bl	___cxa_free_exception
	mov	x0, x20
	bl	__Unwind_Resume
	.loh AdrpLdrGot	Lloh29, Lloh30
	.loh AdrpLdrGot	Lloh27, Lloh28
Lfunc_end2:
	.cfi_endproc
	.section	__TEXT,__gcc_except_tab
	.p2align	2, 0x0
GCC_except_table4:
Lexception2:
	.byte	255                             ; @LPStart Encoding = omit
	.byte	255                             ; @TType Encoding = omit
	.byte	1                               ; Call site Encoding = uleb128
	.uleb128 Lcst_end2-Lcst_begin2
Lcst_begin2:
	.uleb128 Lfunc_begin2-Lfunc_begin2      ; >> Call Site 1 <<
	.uleb128 Ltmp19-Lfunc_begin2            ;   Call between Lfunc_begin2 and Ltmp19
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp19-Lfunc_begin2            ; >> Call Site 2 <<
	.uleb128 Ltmp20-Ltmp19                  ;   Call between Ltmp19 and Ltmp20
	.uleb128 Ltmp21-Lfunc_begin2            ;     jumps to Ltmp21
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp20-Lfunc_begin2            ; >> Call Site 3 <<
	.uleb128 Lfunc_end2-Ltmp20              ;   Call between Ltmp20 and Lfunc_end2
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
Lcst_end2:
	.p2align	2, 0x0
                                        ; -- End function
	.section	__TEXT,__text,regular,pure_instructions
	.private_extern	__ZNSt12length_errorC1B9nqe220106EPKc ; -- Begin function _ZNSt12length_errorC1B9nqe220106EPKc
	.globl	__ZNSt12length_errorC1B9nqe220106EPKc
	.weak_def_can_be_hidden	__ZNSt12length_errorC1B9nqe220106EPKc
	.p2align	2
__ZNSt12length_errorC1B9nqe220106EPKc:  ; @_ZNSt12length_errorC1B9nqe220106EPKc
	.cfi_startproc
; %bb.0:
	stp	x29, x30, [sp, #-16]!           ; 16-byte Folded Spill
	mov	x29, sp
	.cfi_def_cfa w29, 16
	.cfi_offset w30, -8
	.cfi_offset w29, -16
	bl	__ZNSt11logic_errorC2EPKc
Lloh31:
	adrp	x8, __ZTVSt12length_error@GOTPAGE
Lloh32:
	ldr	x8, [x8, __ZTVSt12length_error@GOTPAGEOFF]
	add	x8, x8, #16
	str	x8, [x0]
	ldp	x29, x30, [sp], #16             ; 16-byte Folded Reload
	ret
	.loh AdrpLdrGot	Lloh31, Lloh32
	.cfi_endproc
                                        ; -- End function
	.section	__TEXT,__cstring,cstring_literals
l_.str:                                 ; @.str
	.asciz	"size database file"

l_.str.1:                               ; @.str.1
	.asciz	"negative database file size"

l_.str.2:                               ; @.str.2
	.asciz	": "

l_.str.3:                               ; @.str.3
	.asciz	"basic_string"

.subsections_via_symbols
