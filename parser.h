/**
 * @file    parser.h
 * @brief   Function for initialization.
 */

#ifndef PARSER_H
#define PARSER_H

#include "kmas.h"

/* --- FUNCTION PROTOTYPES --- */

/**
 * @brief Initialization of AssemblerState structure.
 * Allocates memory for data and code segments (256 KB each) and for symbol table.
 * Sets initial sizes to 0.
 *
 * @param state Pointer to the state structure.
 * @param config Pointer to the loaded configuration.
 * @return ERR_NO_ERROR or ERR_OUT_OF_MEMORY.
 */
int assembler_init(AssemblerState *state, const ProgramConfig *config);

/**
 * @brief Frees all allocated memory and pointers inside structure.
 * @param state Pointer to the state structure.
 */
void assembler_free(AssemblerState *state);

/**
 * @brief Controls the translation process (analysis, code generation, output writing).
 * * Opens the input file, performs analysis (Pass 1), resets the file, pointers for data
 *   and code segments, than generates code (Pass 2), and writes final binary to output.
 *
 * @param state Prepared assembler state.
 * @return Ideally ERR_NO_ERROR. when error occurs, coresponding error code.
 */
int process_translation(AssemblerState *state);

#endif