#!/usr/bin/env python3
"""Limit writes on SCSI/UFS disks to listed sector ranges of LUN 0. usage: patch_sd_ro.py <linux tree>
Kernel command line: m23_rw=<start>+<sectors>[,<start>+<sectors>...] in 512-byte units (as in /sys/class/block/*/start,size).
Without it every disk is read-only. efs, modemst, persist and the bootloader stay out of reach even for root."""
import re, sys
from pathlib import Path
p = Path(sys.argv[1]) / "drivers/scsi/sd.c"
orig = p.with_name("sd.c.m23-orig")
if not orig.exists():
    orig.write_bytes(p.read_bytes())
t = orig.read_text(encoding="utf-8")
assert "m23_" not in t, "sd.c.m23-orig nie jest oryginalem"
def sub(a, b):
    global t
    assert t.count(a) == 1, (t.count(a), a)
    t = t.replace(a, b)
sub("""	struct scsi_mode_data data;
	int old_wp = sdkp->write_prot;

""", """	struct scsi_mode_data data;
	int old_wp = sdkp->write_prot;

	if (m23_guarded(sdp) && !(m23_nr_rw && sdp->lun == 0)) {
		sdkp->write_prot = 1;
		set_disk_ro(sdkp->disk, 1);
		sd_first_printk(KERN_NOTICE, sdkp, "m23: read-only, writes are rejected\\n");
		return;
	}

""")
i = t.index("static blk_status_t sd_init_command(struct scsi_cmnd *cmd)\n{")
j = t.index("switch (req_op(rq)) {", i)
t = t[:j] + """if (op_is_write(req_op(rq)) && !m23_write_ok(cmd->device, rq))
		return BLK_STS_IOERR;

	""" + t[j:]
k = re.search(r"^static ", t[t.rindex("#include "):], re.M).start() + t.rindex("#include ")
t = t[:k] + """/* M23 bring-up: efs, modemst and the bootloader share this storage, so writes need an allowed range. */
static struct { sector_t start, len; } m23_rw[4] __ro_after_init;
static int m23_nr_rw __ro_after_init;

static int __init m23_rw_setup(char *s)
{
	while (m23_nr_rw < ARRAY_SIZE(m23_rw)) {
		m23_rw[m23_nr_rw].start = simple_strtoull(s, &s, 10);
		if (*s++ != '+')
			break;
		m23_rw[m23_nr_rw].len = simple_strtoull(s, &s, 10);
		if (!m23_rw[m23_nr_rw].start || !m23_rw[m23_nr_rw].len)
			break;
		m23_nr_rw++;
		if (*s++ != ',')
			break;
	}
	return 1;
}
__setup("m23_rw=", m23_rw_setup);

/* Only the phone's own UFS is guarded, not USB sticks. */
static bool m23_guarded(struct scsi_device *sdp)
{
	return !strncmp(sdp->host->hostt->proc_name ?: "", "ufshcd", 6);
}

static bool m23_write_ok(struct scsi_device *sdp, struct request *rq)
{
	sector_t pos = blk_rq_pos(rq), n = blk_rq_sectors(rq);
	int i;

	if (!m23_guarded(sdp))
		return true;
	for (i = 0; sdp->lun == 0 && i < m23_nr_rw; i++)
		if (pos >= m23_rw[i].start && n <= m23_rw[i].len &&
		    pos - m23_rw[i].start <= m23_rw[i].len - n)
			return true;
	pr_warn_ratelimited("m23: rejected write to lun %llu sector %llu\\n",
			    sdp->lun, (unsigned long long)pos);
	return false;
}

""" + t[k:]
p.write_text(t, encoding="utf-8")
print("sd.c: zalatane")
