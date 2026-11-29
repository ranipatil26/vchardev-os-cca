#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

#define DEV "/dev/vchardev"

int main(void)
{
	char msg[256], out[256];
	int fd = open(DEV, O_RDWR);
	if (fd < 0) { perror("open"); return 1; }

	printf("Enter text to write: ");
	if (!fgets(msg, sizeof(msg), stdin)) return 1;
	msg[strcspn(msg, "\n")] = 0;

	ssize_t w = write(fd, msg, strlen(msg));
	printf("Wrote %zd bytes\n", w);

	lseek(fd, 0, SEEK_SET);
	ssize_t r = read(fd, out, sizeof(out) - 1);
	if (r < 0) { perror("read"); return 1; }
	out[r] = 0;
	printf("Read %zd bytes: %s\n", r, out);

	close(fd);
	return 0;
}
