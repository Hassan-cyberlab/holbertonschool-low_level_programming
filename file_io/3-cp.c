#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "main.h"

#define BUFFER_SIZE 1024

/**
 * close_file - Closes a file descriptor
 * @fd: The file descriptor to close
 */
static void close_file(int fd)
{
	if (close(fd) == -1)
	{
		dprintf(STDERR_FILENO, "Error: Can't close fd %d\n", fd);
		exit(100);
	}
}

/**
 * read_error - Prints the read error and exits
 * @name: Name of the file
 */
static void read_error(char *name)
{
	dprintf(STDERR_FILENO, "Error: Can't read from file %s\n", name);
	exit(98);
}

/**
 * write_error - Prints the write error and exits
 * @name: Name of the file
 */
static void write_error(char *name)
{
	dprintf(STDERR_FILENO, "Error: Can't write to %s\n", name);
	exit(99);
}

/**
 * main - Copies the content of a file to another file
 * @ac: Number of arguments
 * @av: Array of arguments
 *
 * Return: 0 on success
 */
int main(int ac, char **av)
{
	int from, to;
	ssize_t r;
	char buffer[BUFFER_SIZE];

	if (ac != 3)
	{
		dprintf(STDERR_FILENO, "Usage: cp file_from file_to\n");
		exit(97);
	}

	from = open(av[1], O_RDONLY);
	if (from == -1)
		read_error(av[1]);

	to = open(av[2], O_WRONLY | O_CREAT | O_TRUNC, 0664);
	if (to == -1)
		write_error(av[2]);

	while ((r = read(from, buffer, BUFFER_SIZE)) > 0)
	{
		if (write(to, buffer, r) != r)
			write_error(av[2]);
	}
	if (r == -1)
		read_error(av[1]);

	close_file(from);
	close_file(to);

	return (0);
}
