CC = gcc
CFLAGS = -Wall -Wextra -pedantic -ansi

TARGET = kmas.exe

OBJ = main.o parser.o utils.o

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ)

main.o: main.c kmas.h parser.h
	$(CC) $(CFLAGS) -c main.c

parser.o: parser.c parser.h utils.h opcodes.h kmas.h
	$(CC) $(CFLAGS) -c parser.c

utils.o: utils.c utils.h
	$(CC) $(CFLAGS) -c utils.c

clean:
	rm -f $(TARGET) $(OBJ)