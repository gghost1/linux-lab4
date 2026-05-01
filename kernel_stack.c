#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "int_stack.h"

static int parse_int(const char *text, int *value)
{
	char *end;
	long parsed;

	errno = 0;
	parsed = strtol(text, &end, 10);
	if (errno || *end != '\0' || parsed < INT_MIN || parsed > INT_MAX)
		return -EINVAL;

	*value = (int)parsed;
	return 0;
}

static int open_stack(void)
{
	int fd = open(INT_STACK_DEVICE_PATH, O_RDWR);

	if (fd < 0)
		perror("open");

	return fd;
}

static int command_set_size(const char *arg)
{
	int fd;
	int size;
	int ret;

	if (parse_int(arg, &size) || size <= 0) {
		fprintf(stderr, "ERROR: size should be > 0\n");
		return -EINVAL;
	}

	fd = open_stack();
	if (fd < 0)
		return -errno;

	ret = ioctl(fd, INT_STACK_IOCTL_SET_SIZE, &size);
	if (ret < 0) {
		ret = -errno;
		perror("ioctl");
		close(fd);
		return ret;
	}

	close(fd);
	return 0;
}

static int command_push(const char *arg)
{
	int fd;
	int value;
	int saved_errno;
	ssize_t written;

	if (parse_int(arg, &value)) {
		fprintf(stderr, "ERROR: invalid integer\n");
		return -EINVAL;
	}

	fd = open_stack();
	if (fd < 0)
		return -errno;

	written = write(fd, &value, sizeof(value));
	if (written < 0) {
		saved_errno = errno;
		if (saved_errno == ERANGE)
			fprintf(stderr, "ERROR: stack is full\n");
		else
			perror("write");
		close(fd);
		return -saved_errno;
	}

	close(fd);
	return 0;
}

static int pop_once(int fd, int print_null)
{
	int value;
	ssize_t read_bytes = read(fd, &value, sizeof(value));

	if (read_bytes < 0) {
		perror("read");
		return -errno;
	}

	if (read_bytes == 0) {
		if (print_null)
			printf("NULL\n");
		return 1;
	}

	printf("%d\n", value);
	return 0;
}

static int command_pop(void)
{
	int fd;
	int ret;

	fd = open_stack();
	if (fd < 0)
		return -errno;

	ret = pop_once(fd, 1);
	close(fd);

	return ret < 0 ? ret : 0;
}

static int command_unwind(void)
{
	int fd;
	int ret;

	fd = open_stack();
	if (fd < 0)
		return -errno;

	do {
		ret = pop_once(fd, 0);
	} while (ret == 0);

	close(fd);
	return ret < 0 ? ret : 0;
}

static void usage(const char *program)
{
	fprintf(stderr,
		"Usage:\n"
		"  %s set-size N\n"
		"  %s push N\n"
		"  %s pop\n"
		"  %s unwind\n",
		program, program, program, program);
}

int main(int argc, char **argv)
{
	if (argc < 2) {
		usage(argv[0]);
		return -EINVAL;
	}

	if (!strcmp(argv[1], "set-size") && argc == 3)
		return command_set_size(argv[2]);
	if (!strcmp(argv[1], "push") && argc == 3)
		return command_push(argv[2]);
	if (!strcmp(argv[1], "pop") && argc == 2)
		return command_pop();
	if (!strcmp(argv[1], "unwind") && argc == 2)
		return command_unwind();

	usage(argv[0]);
	return -EINVAL;
}
