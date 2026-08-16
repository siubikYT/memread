# memread
memread is an open-source tool designed for debugging programs on linux at the kernel level, any programs that would normally not let gdb or any similar debuggers attach, memread can. It's a work in progress and there's more info on the site https://memread.net.

**Quick start guide:**

1. Compile both memread_client and and memread_driver using Make.
2. Insert the memread driver into the kernel via "sudo insmod memread"
3. Open the compiled memread_client binary (if needed use sudo for permissions to communicate with the driver)

![alt text](https://github.com/siubikYT/memread/blob/main/memread.png?raw=true)

**Information:**

memread is in very early phases of development, it currently only supports hexdumping any ptrace or otherway protected programs and viewing the hexdump in multiple data types for readability. Thanks for your patience and enjoy and possibly contribute!
