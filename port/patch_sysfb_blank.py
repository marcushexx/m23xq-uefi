#!/usr/bin/env python3
"""simpledrm only paints the screen black when it is switched off. Switch the backlight too. usage: patch_sysfb_blank.py <linux folder>"""
import sys
from pathlib import Path
p = Path(sys.argv[1]) / 'drivers/gpu/drm/sysfb/drm_sysfb_modeset.c'; t = p.read_text()
if 'm23_screen_power' in t: print('juz zmienione'); sys.exit()
def r(a, b):
    global t
    assert t.count(a) == 1, (t.count(a), a); t = t.replace(a, b)
i = t.index('#include <'); t = t[:i] + '#include <linux/backlight.h>\n' + t[i:]
r('void drm_sysfb_plane_helper_atomic_update(struct drm_plane *plane,', '''static bool m23_screen_off;

static void m23_screen_power(bool on)
{
	struct backlight_device *bd;

	if (on != m23_screen_off)
		return;
	bd = backlight_device_get_by_type(BACKLIGHT_RAW);
	if (!bd)
		return;
	if (on)
		backlight_enable(bd);
	else
		backlight_disable(bd);
	m23_screen_off = !on;
}

void drm_sysfb_plane_helper_atomic_update(struct drm_plane *plane,''')
r('''	drm_dev_exit(idx);
out_drm_gem_fb_end_cpu_access:''', '''	drm_dev_exit(idx);
	m23_screen_power(true);
out_drm_gem_fb_end_cpu_access:''')
r('''		iosys_map_memset(&sysfb->fb_addr, dst_pitch * i, 0, dst_size);

	drm_dev_exit(idx);''', '''		iosys_map_memset(&sysfb->fb_addr, dst_pitch * i, 0, dst_size);

	m23_screen_power(false);
	drm_dev_exit(idx);''')
p.write_text(t); print('zmienione')
