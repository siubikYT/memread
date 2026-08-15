#include "asm-generic/errno-base.h"
#include "linux/mm_types.h"
#include "linux/printk.h"
#include "linux/types.h"
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/highmem.h>
#include <linux/sched.h>
#include <linux/pid.h>
#include <linux/init.h>
#include <linux/slab.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <asm/uaccess.h>
#include <linux/types.h>
#include <linux/ioctl.h>

#define MAX_BUFFER_SIZE 32768

struct mem_read_request {
  __u32 pid;
  __u32 reserved;

  __u64 address;
  __u64 size;

  __u64 buffer;
};

#define MEMREADER_IOC_READ_MEM  _IOWR('M', 1, struct mem_read_request)

static long memreader_ioctl(struct file* file, unsigned cmd, unsigned long arg) {
  struct mem_read_request req;

  if (cmd != MEMREADER_IOC_READ_MEM) {
    return -ENOTTY;
  }

  if (copy_from_user(&req, (void __user *)arg, sizeof(req))) {
    return -EFAULT;
  }

  struct pid* pid_struct;
  struct task_struct* task;

  pid_struct = find_get_pid(req.pid);
  if (!pid_struct) {
    return -ESRCH;
  }

  task = get_pid_task(pid_struct, PIDTYPE_PID);

  put_pid(pid_struct);

  if (!task) {
    return -ESRCH;
  }

  void* kbuf;

  if (req.size == 0 || req.size > MAX_BUFFER_SIZE) {
    put_task_struct(task);

    return -EINVAL;
  }

  kbuf = kmalloc(req.size, GFP_KERNEL);
  if (!kbuf) {
    put_task_struct(task);

    return -ENOMEM;
  }

  int ret;

  ret = access_process_vm(task, req.address, kbuf, req.size, 0);

  if (ret <= 0) {
    pr_err("access_process_vm failed or read 0 bytes: %d\n", ret);
    
    kfree(kbuf);
    put_task_struct(task);
    
    return -EFAULT;
  }

  if (copy_to_user(u64_to_user_ptr(req.buffer), kbuf, ret)) {

    kfree(kbuf);
    put_task_struct(task);

    return -EFAULT;
  }

  kfree(kbuf);
  put_task_struct(task);

  return 0;
}

static const struct file_operations memreader_fops = { .owner = THIS_MODULE, .unlocked_ioctl = memreader_ioctl };

static struct miscdevice memreader_device = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = "memreader",
    .fops = &memreader_fops,
};


static int MemoryReader_init(void) {
  int ret;
  
  ret = misc_register(&memreader_device);
  if (ret) {
    pr_err("memreader: misc_register failed: %d\n", ret);
    return ret;
  }

  pr_info("memreader: loaded\n");

  return 0;
}

static void MemoryReader_cleanup(void) {
  misc_deregister(&memreader_device);

  pr_info("memreader: unloaded\n");
}

module_init(MemoryReader_init);
module_exit(MemoryReader_cleanup);

MODULE_LICENSE("GPL-3.0");
MODULE_AUTHOR("Octangle");
MODULE_DESCRIPTION("memread, a kernel-level memory read driver for interfacing with userspace for various tasks.");
