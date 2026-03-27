/**
 *  parser.c implementation of the assembler parser and code generator. Processes input file in two passes.
 *  First pass analyzes segments, build symbol table with addresses.
 *  Second pass generates machine code, from symbol table from first pass resolves addresses.
 *  Finally writes output binary file.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "parser.h"
#include "utils.h"
#include "opcodes.h"
#include "kmas.h"

/**
 * definitions for internal use
 */
#define INITIAL_SYMBOLS_CAPACITY 128
#define MAX_LINE_LEN 1024

#define REG_A 0x01
#define REG_B 0x02
#define REG_C 0x03
#define REG_D 0x04
#define REG_S 0x05
#define REG_SP 0x06

/*  data types for internal processing */
/* Data type of variable */
typedef enum
{
    DT_UNKNOWN,
    DT_BYTE,
    DT_DWORD
} DataType;

/* Segment identification and management*/
typedef enum
{
    SEGMENT_NONE,
    SEGMENT_DATA,
    SEGMENT_CODE
} SegmentType;

/* helper types for instruction parsing */

typedef enum
{
    OP_REG,
    OP_IMM,
    OP_OFFSET,
    OP_LABEL,
    OP_UNKNOWN
} OperandType;

typedef struct
{
    OperandType type;
    int value;                     /* Register code or immediate value */
    char symbol[MAX_IDENT_LENGTH]; /* Label or variable name (for OFFSET/JMP) */
} Operand;

int assembler_init(AssemblerState *state, const ProgramConfig *config)
{
    state->config = config;

    state->data_segment = (unsigned char *)malloc(MAX_SEGMENT_SIZE * sizeof(unsigned char));
    if (state->data_segment == NULL)
    {
        return ERR_OUT_OF_MEMORY;
    }
    memset(state->data_segment, 0, MAX_SEGMENT_SIZE);
    state->ds_size = 0;

    state->code_segment = (unsigned char *)malloc(MAX_SEGMENT_SIZE * sizeof(unsigned char));
    if (state->code_segment == NULL)
    {
        free(state->data_segment);
        state->data_segment = NULL;
        return ERR_OUT_OF_MEMORY;
    }
    memset(state->code_segment, 0, MAX_SEGMENT_SIZE);
    state->cs_size = 0;

    state->symbols_capacity = INITIAL_SYMBOLS_CAPACITY;
    state->symbol_table = (Symbol *)malloc(INITIAL_SYMBOLS_CAPACITY * sizeof(Symbol));
    if (state->symbol_table == NULL)
    {
        free(state->data_segment);
        free(state->code_segment);
        state->data_segment = NULL;
        state->code_segment = NULL;
        return ERR_OUT_OF_MEMORY;
    }
    state->symbols_count = 0;

    return ERR_NO_ERROR;
}

void assembler_free(AssemblerState *state)
{
    if (state == NULL)
        return;

    if (state->data_segment != NULL)
    {
        free(state->data_segment);
        state->data_segment = NULL;
    }

    if (state->code_segment != NULL)
    {
        free(state->code_segment);
        state->code_segment = NULL;
    }

    if (state->symbol_table != NULL)
    {
        free(state->symbol_table);
        state->symbol_table = NULL;
    }
}

int is_valid_label(const char *label)
{

    size_t len = strlen(label);
    size_t i;

    if (len > 1)
    {
        if (isdigit((unsigned char)label[1]))
        {
            return ERR_UNRESOLVED_REFERENCE;
        }

        for (i = 1; i < len; i++)
        {
            if (!isalnum((unsigned char)label[i]) && label[i] != '_')
            {
                return ERR_UNRESOLVED_REFERENCE;
            }
        }
        return ERR_NO_ERROR;
    }
    return ERR_UNRESOLVED_REFERENCE;
}

static int add_symbol(AssemblerState *state, const char *name, SymbolType type)
{
    Symbol *sym;

    if (state->symbols_count >= state->symbols_capacity)
    {
        int new_capacity = state->symbols_capacity * 2;
        Symbol *new_table = (Symbol *)realloc(state->symbol_table, new_capacity * sizeof(Symbol));
        if (new_table == NULL)
        {
            return ERR_OUT_OF_MEMORY;
        }
        state->symbol_table = new_table;
        state->symbols_capacity = new_capacity;
    }

    sym = &state->symbol_table[state->symbols_count];
    strncpy(sym->name, name, MAX_IDENT_LENGTH - 1);
    sym->name[MAX_IDENT_LENGTH - 1] = '\0';

    if (type == SYM_LABEL)
        sym->address = state->cs_size;
    else
        sym->address = state->ds_size;

    sym->type = type;

    state->symbols_count++;
    return ERR_NO_ERROR;
}

/* Appends bytes to the specified segment */
static int append_bytes(AssemblerState *state, int value, SegmentType segment, int bytes)
{
    int i;
    if (segment == SEGMENT_DATA)
    {
        if (state->ds_size + bytes > MAX_SEGMENT_SIZE)
        {
            return ERR_DATA_SEGMENT_TOO_LARGE;
        }
        for (i = 0; i < bytes; i++)
        {
            state->data_segment[state->ds_size++] = (unsigned char)((value >> (i * 8)) & 0xFF);
        }
    }
    else if (segment == SEGMENT_CODE)
    {
        if (state->cs_size + bytes > MAX_SEGMENT_SIZE)
        {
            return ERR_CODE_SEGMENT_TOO_LARGE;
        }
        for (i = 0; i < bytes; i++)
        {
            state->code_segment[state->cs_size++] = (unsigned char)((value >> (i * 8)) & 0xFF);
        }
    }
    return ERR_NO_ERROR;
}

/* Parses a data declaration line and appends data to the data segment, on pass one store symbol information, on pass two skip it */
static int parse_data_line(AssemblerState *state, char *line, int line_number, int pass)
{
    char *token;
    char *args_start;
    char *arg_ptr;
    char label_name[MAX_IDENT_LENGTH] = {0};
    DataType data_type = DT_UNKNOWN;
    int err;
    int dup_value; /* value inside DUP */

    /* check for empty line */
    token = strtok(line, " \t\r\n");
    if (token == NULL)
        return ERR_NO_ERROR;

    /* first token must be label name, making sure it's not a data type */
    if (strcmp(token, "DB") == 0 || strcmp(token, "BYTE") == 0 || strcmp(token, "DW") == 0 || strcmp(token, "DWORD") == 0)
    {
        fprintf(stderr, "ERROR on line %d: Missing variable name before data type: '%s'.\n", line_number, token);
        return ERR_UNRESOLVED_REFERENCE;
    }

    strncpy(label_name, token, MAX_IDENT_LENGTH - 1);

    /* second token should be data type */
    token = strtok(NULL, " \t\r\n");
    if (token == NULL)
        return ERR_UNRESOLVED_REFERENCE;

    if (strcmp(token, "DB") == 0 || strcmp(token, "BYTE") == 0)
    {
        data_type = DT_BYTE;
    }
    else if (strcmp(token, "DW") == 0 || strcmp(token, "DWORD") == 0)
    {
        data_type = DT_DWORD;
    }
    else
    {
        return ERR_UNRESOLVED_REFERENCE;
    }

    if (label_name[0] != '\0' && pass == 1)
    {
        err = add_symbol(state, label_name, (data_type == DT_BYTE) ? SYM_VAR_BYTE : SYM_VAR_DWORD);
        if (err != ERR_NO_ERROR)
            return err;

        if (state->config->instructions)
        {
            printf("L%d: DATA %s at DS: %d\n", line_number, label_name, state->ds_size);
        }
    }

    /* Process arguments */
    args_start = token + strlen(token) + 1;
    while (args_start < (line + MAX_LINE_LEN) && *args_start == '\0') /* skip extra spaces */
        args_start++;

    arg_ptr = args_start;
    while (*arg_ptr != '\0')
    {
        /* Skip whitespace */
        while (isspace((unsigned char)*arg_ptr))
            arg_ptr++;
        if (*arg_ptr == '\0')
            break;

        /* String should be only for DT_BYTE */
        if (*arg_ptr == '"')
        {
            if (data_type != DT_BYTE)
                return ERR_SYNTAX_ERROR;
            arg_ptr++; /* skip opening quote */

            while (*arg_ptr != '"' && *arg_ptr != '\0')
            {
                err = append_bytes(state, *arg_ptr, SEGMENT_DATA, 1);
                if (err != ERR_NO_ERROR)
                    return err;
                arg_ptr++;
            }

            if (*arg_ptr == '"')
                arg_ptr++;
        }
        /* look for DUP */
        else if (strstr(arg_ptr, "DUP") != NULL)
        {
            int k;

            /* get number before DUP */
            int count = strtol(arg_ptr, &token, 10);
            if (token == arg_ptr)
                return ERR_SYNTAX_ERROR;

            while (isspace((unsigned char)*token))
                token++;

            if (strncmp(token, "DUP", 3) != 0)
                return ERR_SYNTAX_ERROR;
            token += 3;

            /* skip whitespace to opening parenthesis */
            while (isspace((unsigned char)*token))
                token++;
            if (*token != '(')
                return ERR_SYNTAX_ERROR;
            token++;

            /* evaluate value inside parentheses */
            dup_value = 0;

            while (isspace((unsigned char)*token))
                token++;

            if (*token == '?')
            {
                token++;
            }
            else
            {
                dup_value = strtol(token, &args_start, 10); /* just reuse args_start for endptr */
                token = args_start;
            }

            /* skip whitespace to closing parenthesis */
            while (isspace((unsigned char)*token))
                token++;
            if (*token != ')')
                return ERR_SYNTAX_ERROR;

            token++;
            arg_ptr = token;

            /* write values into data segment */
            for (k = 0; k < count; k++)
            {
                if (data_type == DT_BYTE)
                    err = append_bytes(state, dup_value, SEGMENT_DATA, 1);
                else
                    err = append_bytes(state, dup_value, SEGMENT_DATA, 4);

                if (err != ERR_NO_ERROR)
                    return err;
            }
        }
        /* otherwise, it should be a direct value or '?' */
        else
        {
            int val = 0;
            if (*arg_ptr == '?')
            {
                val = 0;
                arg_ptr++;
            }
            else
            {
                char *endptr;
                val = strtol(arg_ptr, &endptr, 10);
                if (arg_ptr == endptr)
                    return ERR_SYNTAX_ERROR;
                arg_ptr = endptr;
            }

            if (data_type == DT_BYTE)
                err = append_bytes(state, val, SEGMENT_DATA, 1);
            else
                err = append_bytes(state, val, SEGMENT_DATA, 4);
            if (err != ERR_NO_ERROR)
                return err;
        }

        while (isspace((unsigned char)*arg_ptr))
            arg_ptr++;

        /* process comma or end of line */
        if (*arg_ptr == ',')
        {
            arg_ptr++;
        }
        else if (*arg_ptr != '\0')
        {
            /* line not ended properly */
            return ERR_SYNTAX_ERROR;
        }
    }

    return ERR_NO_ERROR;
}

/* Returns register code for given register name, or -1 if invalid */
static int get_register_code(const char *reg)
{
    if (reg == NULL)
        return -1;
    if (strcmp(reg, "A") == 0)
        return REG_A;
    if (strcmp(reg, "B") == 0)
        return REG_B;
    if (strcmp(reg, "C") == 0)
        return REG_C;
    if (strcmp(reg, "D") == 0)
        return REG_D;
    if (strcmp(reg, "S") == 0)
        return REG_S;
    if (strcmp(reg, "SP") == 0)
        return REG_SP;
    return -1;
}

/* returns address of symbol, or -1 if not found */
static int get_symbol_address(AssemblerState *state, const char *name)
{
    int i;
    for (i = 0; i < state->symbols_count; i++)
    {
        if (strcmp(state->symbol_table[i].name, name) == 0)
            return state->symbol_table[i].address;
    }
    return -1;
}

/* Parses an operand string into an Operand structure, valid types are Registers, Offsets, Labels, and Immediate values */
static int parse_operand(char *str, Operand *op)
{
    char *endptr;
    int reg;

    while (isspace((unsigned char)*str))
        str++;

    /* Register */
    reg = get_register_code(str);
    if (reg != -1)
    {
        op->type = OP_REG;
        op->value = reg;
        return ERR_NO_ERROR;
    }

    /* Offset */
    if (strncmp(str, "OFFSET", 6) == 0)
    {
        char *ptr = str + 6;
        if (!isspace((unsigned char)*ptr))
            return ERR_SYNTAX_ERROR;
        while (isspace((unsigned char)*ptr))
            ptr++;

        op->type = OP_OFFSET;
        strncpy(op->symbol, ptr, MAX_IDENT_LENGTH - 1);
        return ERR_NO_ERROR;
    }

    /* Label */
    if (str[0] == '@' && is_valid_label(str) == ERR_NO_ERROR)
    {
        op->type = OP_LABEL;
        strncpy(op->symbol, str, MAX_IDENT_LENGTH - 1);
        return ERR_NO_ERROR;
    }

    /* Immediate value */
    op->value = strtol(str, &endptr, 10);
    if (str != endptr && *endptr == '\0')
    {
        op->type = OP_IMM;
        return ERR_NO_ERROR;
    }

    return ERR_SYNTAX_ERROR;
}

/* processes instruction name and appends corresponding machine code to code_segment in AssemblerState, controls instruction operands semantics */
static int parse_instructions(AssemblerState *state, char *instruction_name, char *args_str, int line_number, int pass)
{
    int opcode;
    Operand op1, op2;
    char *arg1_str, *arg2_str;

    memset(&op1, 0, sizeof(Operand));
    memset(&op2, 0, sizeof(Operand));

    /* parse operands*/
    arg1_str = strtok(args_str, ",");
    if (arg1_str)
    {
        trim_line(arg1_str);
        arg2_str = strtok(NULL, ",");
        if (arg2_str)
        {
            trim_line(arg2_str);
        }
    }
    else
    {
        arg2_str = NULL;
    }

    /* Instructions without operands */
    if (strcmp(instruction_name, "HALT") == 0)
        return append_bytes(state, OP_HALT, SEGMENT_CODE, 1);
    if (strcmp(instruction_name, "NOP") == 0)
        return append_bytes(state, OP_NOP, SEGMENT_CODE, 1);
    if (strcmp(instruction_name, "MOVSD") == 0)
        return append_bytes(state, OP_MOVSD, SEGMENT_CODE, 1);
    if (strcmp(instruction_name, "RET") == 0)
        return append_bytes(state, OP_RET, SEGMENT_CODE, 1);

    /* Instructions with only one operand (Register)*/
    opcode = -1;
    if (strcmp(instruction_name, "PUSH") == 0)
        opcode = OP_PUSH;
    else if (strcmp(instruction_name, "POP") == 0)
        opcode = OP_POP;
    else if (strcmp(instruction_name, "INC") == 0)
        opcode = OP_INC;
    else if (strcmp(instruction_name, "DEC") == 0)
        opcode = OP_DEC;
    else if (strcmp(instruction_name, "NOT") == 0)
        opcode = OP_NOT;
    else if (strcmp(instruction_name, "OUTD") == 0)
        opcode = OP_OUTD;
    else if (strcmp(instruction_name, "OUTC") == 0)
        opcode = OP_OUTC;
    else if (strcmp(instruction_name, "OUTS") == 0)
        opcode = OP_OUTS;
    else if (strcmp(instruction_name, "INPD") == 0)
        opcode = OP_INPD;
    else if (strcmp(instruction_name, "INPC") == 0)
        opcode = OP_INPC;
    else if (strcmp(instruction_name, "INPS") == 0)
        opcode = OP_INPS;

    if (opcode != -1)
    {
        if (!arg1_str || arg2_str)
        {
            fprintf(stderr, "ERROR on line %d: Instruction %s must have exactly one argument.\n", line_number, instruction_name);
            return ERR_SYNTAX_ERROR;
        }

        /* Check if first operand is a register */
        if (parse_operand(arg1_str, &op1) != ERR_NO_ERROR || op1.type != OP_REG)
            return ERR_SYNTAX_ERROR;

        append_bytes(state, opcode, SEGMENT_CODE, 1);
        return append_bytes(state, op1.value, SEGMENT_CODE, 1);
    }

    /* instructions with 2 operands */
    if (strcmp(instruction_name, "MOV") == 0)
        opcode = OP_MOV;
    else if (strcmp(instruction_name, "LOAD") == 0)
        opcode = OP_LOAD;
    else if (strcmp(instruction_name, "STOR") == 0)
        opcode = OP_STOR;
    else if (strcmp(instruction_name, "ADD") == 0)
        opcode = OP_ADD;
    else if (strcmp(instruction_name, "SUB") == 0)
        opcode = OP_SUB;
    else if (strcmp(instruction_name, "MUL") == 0)
        opcode = OP_MUL;
    else if (strcmp(instruction_name, "DIV") == 0)
        opcode = OP_DIV;
    else if (strcmp(instruction_name, "AND") == 0)
        opcode = OP_AND;
    else if (strcmp(instruction_name, "OR") == 0)
        opcode = OP_OR;
    else if (strcmp(instruction_name, "XOR") == 0)
        opcode = OP_XOR;
    else if (strcmp(instruction_name, "SHL") == 0)
        opcode = OP_SHL;
    else if (strcmp(instruction_name, "SHR") == 0)
        opcode = OP_SHR;
    else if (strcmp(instruction_name, "CMP") == 0)
        opcode = OP_CMP;

    if (opcode != -1)
    {
        if (!arg1_str || !arg2_str)
        {
            fprintf(stderr, "ERROR on line %d: Instruction %s requires two arguments.\n", line_number, instruction_name);
            return ERR_SYNTAX_ERROR;
        }

        if (parse_operand(arg1_str, &op1) != ERR_NO_ERROR || parse_operand(arg2_str, &op2) != ERR_NO_ERROR)
            return ERR_SYNTAX_ERROR;

        if (op1.type != OP_REG)
            return ERR_SYNTAX_ERROR;

        if (op2.type == OP_REG)
        {
            append_bytes(state, opcode + 1, SEGMENT_CODE, 1);
            append_bytes(state, op1.value, SEGMENT_CODE, 1);
            return append_bytes(state, op2.value, SEGMENT_CODE, 1);
        }
        else if (op2.type == OP_IMM || op2.type == OP_OFFSET)
        {
            int imm_value = op2.value;

            if (pass == 2 && op2.type == OP_OFFSET)
            {
                int addr = get_symbol_address(state, op2.symbol);
                if (addr == -1)
                {
                    fprintf(stderr, "ERROR on line %d: Unresolved reference to symbol %s\n", line_number, op2.symbol);
                    return ERR_UNRESOLVED_REFERENCE;
                }
                imm_value = addr;
            }

            append_bytes(state, opcode, SEGMENT_CODE, 1);
            append_bytes(state, op1.value, SEGMENT_CODE, 1);
            return append_bytes(state, imm_value, SEGMENT_CODE, 4);
        }
        return ERR_SYNTAX_ERROR;
    }

    /* jump instructions */
    if (strcmp(instruction_name, "JMP") == 0)
        opcode = OP_JMP;
    else if (strcmp(instruction_name, "JE") == 0)
        opcode = OP_JE;
    else if (strcmp(instruction_name, "JNE") == 0)
        opcode = OP_JNE;
    else if (strcmp(instruction_name, "JG") == 0)
        opcode = OP_JG;
    else if (strcmp(instruction_name, "JGE") == 0)
        opcode = OP_JGE;
    else if (strcmp(instruction_name, "JNG") == 0)
        opcode = OP_JNG;
    else if (strcmp(instruction_name, "JL") == 0)
        opcode = OP_JL;
    else if (strcmp(instruction_name, "JLE") == 0)
        opcode = OP_JLE;
    else if (strcmp(instruction_name, "JNL") == 0)
        opcode = OP_JNL;
    else if (strcmp(instruction_name, "CALL") == 0)
        opcode = OP_CALL;

    if (opcode != -1)
    {
        int jump_address = 0;
        if (!arg1_str || parse_operand(arg1_str, &op1) != ERR_NO_ERROR)
            return ERR_SYNTAX_ERROR;

        if (op1.type == OP_REG)
        {
            if (opcode == OP_JMP || opcode == OP_CALL)
            {
                append_bytes(state, opcode + 1, SEGMENT_CODE, 1);
                return append_bytes(state, op1.value, SEGMENT_CODE, 1);
            }
            return ERR_SYNTAX_ERROR;
        }

        if (pass == 2)
        {
            /* calculate jump address */
            if (op1.type == OP_LABEL || op1.type == OP_OFFSET)
            {
                int addr = get_symbol_address(state, op1.symbol);
                if (addr == -1)
                {
                    fprintf(stderr, "ERROR on line %d: Undefined label '%s'\n", line_number, op1.symbol);
                    return ERR_UNRESOLVED_REFERENCE;
                }
                jump_address = addr;
            }
            else
            {
                jump_address = op1.value;
            }

            if (opcode != OP_JMP && opcode != OP_CALL)
            {
                int current_ip = state->cs_size;
                int instr_len = 5;
                jump_address = jump_address - (current_ip + instr_len);
            }
        }

        append_bytes(state, opcode, SEGMENT_CODE, 1);
        return append_bytes(state, jump_address, SEGMENT_CODE, 4); /* placeholder for address */
    }

    return ERR_SYNTAX_ERROR;
}

/* parsing code segment line, same as parse_data_line on pass one store symbol information, on pass two skip it */

static int parse_code_line(AssemblerState *state, char *line, int line_number, int pass)
{
    int res;
    char *token;
    char *args_ptr;
    char instr_name[MAX_IDENT_LENGTH];
    int start_cs_addr;
    char line_copy[MAX_LINE_LEN];
    char args_copy[MAX_LINE_LEN];

    strcpy(line_copy, line);
    token = strtok(line, " \t\r\n");

    if (token == NULL)
        return ERR_NO_ERROR;

    /*label detection*/
    if (token[0] == '@')
    {
        size_t len = strlen(token);

        if (token[len - 1] == ':')
        {
            token[len - 1] = '\0';
            /* validate label */
            res = is_valid_label(token);
            if (res != ERR_NO_ERROR)
            {
                fprintf(stderr, "ERROR on line %d: Invalid label name '%s'\n", line_number, token);
                return res;
            }
            if (pass == 1) /* save to table only on first pass, second pass uses it*/
            {
                res = add_symbol(state, token, SYM_LABEL);
                if (res != ERR_NO_ERROR)
                    return res;
            }
            /* check for other tokens, othervise return */
            token = strtok(NULL, " \t\r\n");
            if (token == NULL)
                return ERR_NO_ERROR;
        }
    }

    /* instruction preparation */

    start_cs_addr = state->cs_size;
    strncpy(instr_name, token, MAX_IDENT_LENGTH - 1);
    instr_name[MAX_IDENT_LENGTH - 1] = '\0';

    args_ptr = strstr(line_copy, instr_name);
    if (args_ptr)
    {
        args_ptr += strlen(instr_name);
        trim_line(args_ptr);
    }

    /* instruction processing */
    strcpy(args_copy, (args_ptr ? args_ptr : ""));
    res = parse_instructions(state, instr_name, args_copy, line_number, pass);

    if (res != ERR_NO_ERROR)
    {
        fprintf(stderr, "ERROR on line %d: Invalid instruction '%s'\n", line_number, instr_name);
        return res;
    }

    /* instruction output */
    if (state->config->instructions && pass == 2)
    {
        printf("L%d: %s %s at CS: %d\n",
               line_number,
               instr_name,
               (args_ptr && *args_ptr) ? args_ptr : "",
               start_cs_addr);
    }

    return ERR_NO_ERROR;
}

/* goes through inputfile line by line and dictated how to parse it, pass one and two are handled in deeper functions*/
static int pass(AssemblerState *state, FILE *input, int pass)
{
    char line[MAX_LINE_LEN];
    int line_number = 0;
    int res;
    SegmentType current_segment = SEGMENT_NONE;

    while (fgets(line, MAX_LINE_LEN, input) != NULL)
    {
        line_number++;

        remove_comments(line);
        trim_line(line);

        if (strlen(line) == 0)
        {
            continue;
        }

        if (strcmp(line, ".DATA") == 0)
        {
            current_segment = SEGMENT_DATA;
            continue;
        }
        else if (strcmp(line, ".CODE") == 0)
        {
            current_segment = SEGMENT_CODE;
            continue;
        }
        else if (strcmp(line, ".KMA") == 0)
        {
            current_segment = SEGMENT_NONE;
            continue;
        }

        switch (current_segment)
        {
        case SEGMENT_DATA:
            res = parse_data_line(state, line, line_number, pass);
            if (res != ERR_NO_ERROR)
            {
                fprintf(stderr, "ERROR on line %d: Data parse error\n", line_number);
                return res;
            }
            break;
        case SEGMENT_CODE:
            res = parse_code_line(state, line, line_number, pass);
            if (res != ERR_NO_ERROR)
            {
                fprintf(stderr, "ERROR on line %d: Code parse error\n", line_number);
                return res;
            }
            break;
        default:
            fprintf(stderr, "ERROR on line %d: Line outside of any segment.\n", line_number);
            return ERR_SYNTAX_ERROR;
            break;
        }
    }

    return ERR_NO_ERROR;
}

/* generates output binary file from data in AssemblerState */
static int generate_output(AssemblerState *state)
{
    FILE *output_file;
    unsigned char terminator = 0;

    /* file handle */
    output_file = fopen(state->config->output_file, "wb");
    if (!output_file)
    {
        fprintf(stderr, "ERROR: Cannot open output file '%s'.\n", state->config->output_file);
        return ERR_FILE_ACCESS_FAILURE;
    }

    /* header with data segment size */
    fwrite("KMX", 1, 3, output_file);
    fwrite(&state->ds_size, sizeof(int), 1, output_file);

    /* data segment */
    if (state->ds_size == 0)
    {
        fprintf(stderr, "ERROR: Data segment is empty.\n");
        return ERR_UNRESOLVED_REFERENCE;
    }
    if (state->ds_size > 0)
    {
        fwrite(state->data_segment, 1, state->ds_size, output_file);
    }

    /* Code segment */
    if (state->cs_size == 0)
    {
        fprintf(stderr, "ERROR: Code segment is empty.\n");
        return ERR_UNRESOLVED_REFERENCE;
    }
    if (state->cs_size > 0)
    {
        fwrite(state->code_segment, 1, state->cs_size, output_file);
    }

    /* terminator */
    if (state->code_segment[state->cs_size - 1] != OP_HALT)
        fwrite(&terminator, 1, 1, output_file);

    fclose(output_file);
    return ERR_NO_ERROR;
}

int process_translation(AssemblerState *state)
{
    FILE *input_file;
    int result;

    input_file = fopen(state->config->input_file, "r");
    if (input_file == NULL)
    {
        fprintf(stderr, "ERROR: Cannot open input file '%s'.\n", state->config->input_file);
        return ERR_FILE_ACCESS_FAILURE;
    }

    if (state->config->verbose)
    {
        printf("INFO: Starting analysis of symbols...\n");
    }

    result = pass(state, input_file, 1); /* first pass */
    if (result != ERR_NO_ERROR)
    {
        fclose(input_file);
        return result;
    }

    if (state->config->verbose)
    {
        printf("INFO: Analysis complete, found %d symbols.\n", state->symbols_count);
        printf("INFO: Starting code generation...\n");
    }

    /* reset "address counters" */
    rewind(input_file);
    state->cs_size = 0;
    state->ds_size = 0;

    result = pass(state, input_file, 2); /* second pass */

    if (result != ERR_NO_ERROR)
    {
        fclose(input_file);
        return result;
    }

    fclose(input_file);

    result = generate_output(state);
    if (result == ERR_NO_ERROR && state->config->verbose)
        printf("INFO: Output generated successfully.\n");

    return result;
}
