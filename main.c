/**
 * main.c prepares structures for parser, handles command line arguments and starts the translation process.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kmas.h"
#include "parser.h"

void print_usage()
{
    printf("Usage: kmas.exe <input_file.kas> [<output_file.kmx>] [-v] [-i]\n");
    printf("Options:\n");
    printf("  <output_file>   Specify output file name\n");
    printf("  -v              Enable verbose mode\n");
    printf("  -i              Include instructions in output\n");
    printf("Example:\n");
    printf("  kmas.exe mersenne.kas mersenne.kmx -v -i\n");
}

/**
 * @brief Sets the default output file name based on the input file name, changing its suffix to '.kmx'.
 *
 * @param input_file The name of the input file.
 * @param output_file The buffer to store the output file name.
 */
void set_default_output_name(const char *input_file, char *output_file)
{
    char *dot = strrchr(input_file, '.');
    size_t len;

    if (dot)
    {
        len = dot - input_file;
    }
    else
    {
        len = strlen(input_file);
    }

    strncpy(output_file, input_file, len);
    output_file[len] = '\0';
    strcat(output_file, ".kmx");
}

int has_valid_suffix(const char *filename, const char *suffix)
{
    const char *dot = strrchr(filename, '.');
    return (dot && strcmp(dot, suffix) == 0);
}

/**
 * @brief Parses command line arguments to configure the assembler.
 *
 * @param argc The number of command line arguments.
 * @param argv The command line arguments.
 * @param config The ProgramConfig structure to fill.
 * @return Ideally ERR_NO_ERROR, otherwise ERR_INVALID_INPUT_FILE.
 */
int parse_arguments(int argc, char *argv[], ProgramConfig *config)
{
    int file_count = 0;
    int i;
    for (i = 1; i < argc; i++)
    {
        /* Handle possible flags */
        if (strcmp(argv[i], "-v") == 0)
        {
            config->verbose = 1;
        }
        else if (strcmp(argv[i], "-i") == 0)
        {
            config->instructions = 1;
        }
        else if (argv[i][0] == '-')
        {
            printf("Unknown option: %s\n", argv[i]);
            return ERR_INVALID_INPUT_FILE;
        }
        else
        {
            /* Handle file names and extension, so in future functions can assume the correct format */
            if (file_count == 0)
            {
                if (!has_valid_suffix(argv[i], ".kas"))
                {
                    printf("Input file must have .kas extension\n");
                    return ERR_INVALID_INPUT_FILE;
                }
                strncpy(config->input_file, argv[i], MAX_PATH_LENGTH - 1);
                file_count++;
            }
            else if (file_count == 1)
            {

                if (!has_valid_suffix(argv[i], ".kmx"))
                {
                    sprintf(config->output_file, "%s.kmx", argv[i]);
                }
                else
                {
                    strncpy(config->output_file, argv[i], MAX_PATH_LENGTH - 1);
                }
                file_count++;
            }
            else
            {
                printf("Provided too many files.\n");
                printf(" %s\n", argv[i]);
                return ERR_INVALID_INPUT_FILE;
            }
        }
    }

    if (file_count < 1)
    {
        return ERR_INVALID_INPUT_FILE;
    }

    return ERR_NO_ERROR;
}

int main(int argc, char *argv[])
{

    ProgramConfig config;
    AssemblerState state;
    int result;

    memset(&config, 0, sizeof(ProgramConfig));
    memset(&state, 0, sizeof(AssemblerState));

    result = parse_arguments(argc, argv, &config);
    if (result == ERR_INVALID_INPUT_FILE)
    {
        print_usage();
        return result;
    }

    if (strlen(config.output_file) == 0)
    {
        set_default_output_name(config.input_file, config.output_file);
    }

    if (config.verbose)
    {
        printf("Configuration:\n");
        printf("Input File: %s\n", config.input_file);
        printf("Output File: %s\n", config.output_file);
        printf("Verbose: %s\n", config.verbose ? "Yes" : "No");
        printf("Instructions: %s\n", config.instructions ? "Yes" : "No");
    }

    result = assembler_init(&state, &config);
    if (result == ERR_OUT_OF_MEMORY)
    {
        fprintf(stderr, "ERROR: Failed to initialize assembler state.");
        return result;
    }

    result = process_translation(&state);
    if (result == ERR_NO_ERROR)
    {
        if (config.verbose)
        {
            printf("INFO: Translation completed successfully.\n");
            printf("Output written to: %s\n", config.output_file);
        }
    }
    else
    {
        fprintf(stderr, "ERROR: Translation failed with error code %d.\n", result);
    }

    assembler_free(&state);

    return result;
}