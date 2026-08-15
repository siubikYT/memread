#include <stdio.h>
#include <unistd.h>

int main(void)
{
    static char data[] = "Hello World!";

    printf("PID: %d\n", getpid());
    printf("Address: %p\n", (void *)data);

    for (;;)
        sleep(1);
}

