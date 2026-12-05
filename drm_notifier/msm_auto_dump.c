/* 开机后自动把内核日志（kmsg）转储到 /sdcard，便于无 root 环境取日志 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/kmsg_dump.h>
#include <linux/kthread.h>
#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/slab.h>
#include <linux/err.h>

#define DUMP_BUF_SIZE (256 * 1024)

static char *dump_buf;
static struct kmsg_dumper kdumper;

static void auto_dump_cb(struct kmsg_dumper *d, enum kmsg_dump_reason reason)
{
	size_t len = 0;
	loff_t pos = 0;
	struct file *f;

	if (!dump_buf)
		return;
	if (!kmsg_dump_get_buffer(d, false, dump_buf, DUMP_BUF_SIZE - 1, &len))
		return;
	if (!len)
		return;
	dump_buf[len] = '\0';

	{
		const char *paths[] = {
			"/data/media/0/dsh-work6/dM/dmesg_auto.txt",
			"/data/local/tmp/dmesg_auto.txt",
			"/cache/dmesg_auto.txt",
			"/data/dmesg_auto.txt",
		};
		int i, done = 0;
		for (i = 0; i < ARRAY_SIZE(paths); i++) {
			f = filp_open(paths[i], O_WRONLY | O_CREAT | O_TRUNC, 0644);
			if (IS_ERR(f)) {
				pr_err("auto_dump: open %s failed %ld\n", paths[i], PTR_ERR(f));
				continue;
			}
			pos = 0;
			kernel_write(f, dump_buf, len, &pos);
			filp_close(f, NULL);
			pr_info("auto_dump: wrote %zu bytes to %s\n", len, paths[i]);
			done = 1;
			break;
		}
		if (!done)
			pr_err("auto_dump: all paths failed\n");
	}
}

static int auto_dump_thread(void *data)
{
	ssleep(120);			/* 等 /sdcard 挂载、系统起来 */
	kmsg_dump(KMSG_DUMP_OOPS);
	ssleep(180);			/* 再抓一次，覆盖为更完整内容 */
	kmsg_dump(KMSG_DUMP_OOPS);
	return 0;
}

static int __init auto_dump_init(void)
{
	dump_buf = kmalloc(DUMP_BUF_SIZE, GFP_KERNEL);
	if (!dump_buf)
		return -ENOMEM;
	kdumper.dump = auto_dump_cb;
	kdumper.max_reason = KMSG_DUMP_OOPS;
	if (kmsg_dump_register(&kdumper))
		return -EBUSY;
	kthread_run(auto_dump_thread, NULL, "ksu-autodump");
	pr_info("auto_dump: registered\n");
	return 0;
}
late_initcall(auto_dump_init);
