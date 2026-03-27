/**
 * @file    utils.h
 * @brief   Helpers for string manipulation.
 */

#ifndef UTILS_H
#define UTILS_H

/**
 * @brief Removes comments from a line.
 *
 * Function replaces semicolon (;) with character '\0'.
 * Semicolon is not replaces when inside quotes.
 *
 * @param line will be modified.
 */
void remove_comments(char *line);

/**
 * @brief Removes whitespaces from the beginning and end of a line.
 *
 * @param line will be modified.
 */
void trim_line(char *line);

#endif /* UTILS_H */