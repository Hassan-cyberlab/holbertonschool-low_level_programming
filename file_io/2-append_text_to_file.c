#include <fcntl.h>
#include <unistd.h>
#include "main.h"

/**
 * append_text_to_file - Adds text at the end of a file
 * @filename: Name of the file
 * @text_content: Text to add
 *
 * Return: 1 on success, -1 on failure
 */
int append_text_to_file(const char *filename, char *text_content)
{
	int fd;
	ssize_t len = 0;
	ssize_t w = 0;

	if (filename == NULL)
		return (-1);

	fd = open(filename, O_WRONLY | O_APPEND);
	if (fd == -1)
		return (-1);

	if (text_content != NULL)
	{
		while (text_content[len] != '\0')
			len++;
		w = write(fd, text_content, len);
	}

	close(fd);
	if (w != len)
		return (-1);

	return (1);
}
