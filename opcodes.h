/**
 * @file    opcodes.h
 * @brief   Operation codes (OpCodes) for KM processor.
 *
 */
#ifndef OPCODES_H
#define OPCODES_H

/* --- Stopping and empty instructions --- */
#define OP_HALT 0x00
#define OP_NOP 0x90
#define OP_RET 0x82

/* --- Instructions for moving data (base opcodes for im32) --- */
/* Instructions with reg reg are base + 1 */
#define OP_MOV 0x10
#define OP_MOVSD 0x12
#define OP_LOAD 0x13
#define OP_STOR 0x15

/* --- Stack --- */
#define OP_PUSH 0x20
#define OP_POP 0x21

/* --- Arithmetic (Base opcodes) --- */
/* Instructions with reg reg are base + 1 */
#define OP_ADD 0x30
#define OP_SUB 0x32
#define OP_MUL 0x34
#define OP_DIV 0x36
#define OP_INC 0x38
#define OP_DEC 0x39

/* --- Logic (Base opcodes) --- */
#define OP_AND 0x40
#define OP_OR 0x42
#define OP_XOR 0x44
#define OP_NOT 0x46

/* --- Bit movement like --- */
#define OP_SHL 0x50
#define OP_SHR 0x52

/* --- Compare --- */
#define OP_CMP 0x60

/* --- Jump --- */
#define OP_JMP 0x70
#define OP_JE 0x72
#define OP_JNE 0x73
#define OP_JG 0x74
#define OP_JGE 0x75
#define OP_JNG 0x76
#define OP_JL 0x77
#define OP_JLE 0x78
#define OP_JNL 0x79
#define OP_CALL 0x80

/* --- input and output --- */
#define OP_OUTD 0xF0
#define OP_OUTC 0xF1
#define OP_OUTS 0xF2
#define OP_INPD 0xF3
#define OP_INPC 0xF4
#define OP_INPS 0xF5

#endif