/**
 * @file    kmas.h
 * @brief   Definitions of global constants, data structures and error codes.
 */

#ifndef KMAS_H
#define KMAS_H

/* --- GLOBALCONSTANTS --- */
#define MAX_PATH_LENGTH 260
#define MAX_IDENT_LENGTH 64
#define MAX_SEGMENT_SIZE (256 * 1024) /* 256 KB */

/* --- ERROR CODES --- */
#define ERR_NO_ERROR 0
#define ERR_INVALID_INPUT_FILE 1
#define ERR_INVALID_OUTPUT_FILE 2
#define ERR_SYNTAX_ERROR 3
#define ERR_FILE_ACCESS_FAILURE 4
#define ERR_OUT_OF_MEMORY 5
#define ERR_UNRESOLVED_REFERENCE 6
#define ERR_CODE_SEGMENT_TOO_LARGE 7
#define ERR_DATA_SEGMENT_TOO_LARGE 8

/* --- DATA TYPES --- */

/* Type of symbol in table of symbols. */
typedef enum
{
    SYM_UNKNOWN = 0,
    SYM_VAR_DWORD,
    SYM_VAR_BYTE,
    SYM_LABEL
} SymbolType;

/* Record of a symbol. Used in symbol table management. In pass 1, it holds the symbol's name, address and type, in pass 2 its used to calculate final address.*/
typedef struct
{
    char name[MAX_IDENT_LENGTH];
    int address;
    SymbolType type;
} Symbol;

/* --- MAIN STRUCTURES --- */

/* Configuration for the program. Is filled at start of program than it never changes.*/
typedef struct
{
    char input_file[MAX_PATH_LENGTH];
    char output_file[MAX_PATH_LENGTH];
    int verbose;
    int instructions;
} ProgramConfig;

/* State of the assembler during processing. Stores program configuration and holds separated data segment, code segment and symbol table. */
typedef struct
{
    const ProgramConfig *config;

    unsigned char *data_segment;
    int ds_size;

    unsigned char *code_segment;
    int cs_size;

    Symbol *symbol_table;
    int symbols_count;
    int symbols_capacity;

} AssemblerState;

#endif