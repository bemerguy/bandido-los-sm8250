// SPDX-License-Identifier: GPL-2.0
#include <linux/cred.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/uidgid.h>

#ifdef CONFIG_KSU_SUSFS_SPOOF_CMDLINE_OR_BOOTCONFIG
extern struct static_key_false susfs_is_fake_cmdline_or_bootconfig_buffer_set;
extern void susfs_spoof_cmdline_or_bootconfig(struct seq_file *m);
#endif

static char *sanitized_command_line;

static const struct {
	const char *key;
	const char *val; /* NULL = strip token completely */
} cmdline_overrides[] __initconst = {
	{ "androidboot.verifiedbootstate=", "green" },
	{ "androidboot.warranty_bit=", "0" },
	{ "androidboot.wb.snapQB=", "" },
	{ "androidboot.ulcnt=", "0" },
	{ "android.is_aosp=", NULL },
};

static void __init build_sanitized_cmdline(void)
{
	const char *src = saved_command_line;
	char *dst, *out;
	size_t len = strlen(src);

	/* +64 bytes headroom in case a replacement value is longer than original */
	out = kmalloc(len + 64, GFP_KERNEL);
	if (!out)
		return;

	dst = out;
	while (*src) {
		const char *tok_end;
		size_t tok_len;
		bool matched = false;
		int i;

		while (*src == ' ')
			src++;
		if (!*src)
			break;

		tok_end = strchr(src, ' ');
		tok_len = tok_end ? (size_t)(tok_end - src) : strlen(src);

		for (i = 0; i < ARRAY_SIZE(cmdline_overrides); i++) {
			size_t klen = strlen(cmdline_overrides[i].key);

			if (tok_len >= klen &&
			    !strncmp(src, cmdline_overrides[i].key, klen)) {
				matched = true;
				if (cmdline_overrides[i].val) {
					if (dst != out)
						*dst++ = ' ';
					memcpy(dst, cmdline_overrides[i].key, klen);
					dst += klen;
					strcpy(dst, cmdline_overrides[i].val);
					dst += strlen(cmdline_overrides[i].val);
				}
				break;
			}
		}

		if (!matched) {
			if (dst != out)
				*dst++ = ' ';
			memcpy(dst, src, tok_len);
			dst += tok_len;
		}

		src += tok_len;
	}

	*dst = '\0';
	sanitized_command_line = out;
}

static int cmdline_proc_show(struct seq_file *m, void *v)
{
#ifdef CONFIG_KSU_SUSFS_SPOOF_CMDLINE_OR_BOOTCONFIG
	if (static_branch_likely(&susfs_is_fake_cmdline_or_bootconfig_buffer_set)) {
		susfs_spoof_cmdline_or_bootconfig(m);
		seq_putc(m, '\n');
		return 0;
	}
#endif
	if (uid_eq(current_uid(), GLOBAL_ROOT_UID) || !sanitized_command_line)
		seq_puts(m, saved_command_line);
	else
		seq_puts(m, sanitized_command_line);
	seq_putc(m, '\n');
	return 0;
}

static int __init proc_cmdline_init(void)
{
	build_sanitized_cmdline();
	proc_create_single("cmdline", 0, NULL, cmdline_proc_show);
	return 0;
}
fs_initcall(proc_cmdline_init);
