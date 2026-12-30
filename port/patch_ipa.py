#!/usr/bin/env python3
"""Step-by-step IPA firmware loading for the M23, with an optional TrustZone shutdown first (as Samsung's
"qcom,pil-force-shutdown"). Module options: force_shutdown=0/1, step_ms=delay after each logged step.
usage: patch_ipa.py <linux source dir>"""
import re, sys
p = sys.argv[1] + '/drivers/net/ipa/ipa_main.c'
t = open(p, encoding='utf-8').read()
t = re.sub(r'\t/\* m23xq: the bootloader.*?\n\n', '', t, flags=re.S)
def r(a, b):
    global t
    assert t.count(a) == 1, (t.count(a), a)
    t = t.replace(a, b)
if 'm23_step' not in t:
    r('static int ipa_firmware_load(struct device *dev)\n{', '''static int force_shutdown;
module_param(force_shutdown, int, 0444);
static int step_ms;
module_param(step_ms, int, 0444);

static void m23_step(struct device *dev, const char *what, int ret)
{
	dev_info(dev, "m23 step: %s: %d\\n", what, ret);
	if (step_ms)
		msleep(step_ms);
}

static int ipa_firmware_load(struct device *dev)
{''')
    r('\tret = qcom_mdt_load(dev, fw, path, IPA_PAS_ID, virt, phys, size, NULL);\n', '''\tif (force_shutdown) {
		m23_step(dev, "before shutdown", 0);
		m23_step(dev, "shutdown", qcom_pas_shutdown(IPA_PAS_ID));
	}
	m23_step(dev, "before load", 0);
	ret = qcom_mdt_load(dev, fw, path, IPA_PAS_ID, virt, phys, size, NULL);
	m23_step(dev, "load", ret);
''')
    r('\t\tret = qcom_pas_auth_and_reset(IPA_PAS_ID);\n', '\t\tret = qcom_pas_auth_and_reset(IPA_PAS_ID);\n\t\tm23_step(dev, "auth and reset", ret);\n')
    r('\tret = ipa_setup(ipa);\n\tif (ret)\n\t\tgoto err_deconfig;\ndone:', '\tret = ipa_setup(ipa);\n\tm23_step(dev, "setup", ret);\n\tif (ret)\n\t\tgoto err_deconfig;\ndone:')
    r('\tret = pm_runtime_get_sync(dev);\n\tif (WARN_ON(ret < 0))\n\t\tgoto err_power_put;\n\n\tret = ipa_config', '\tm23_step(dev, "before power", 0);\n\tret = pm_runtime_get_sync(dev);\n\tm23_step(dev, "power", ret);\n\tif (WARN_ON(ret < 0))\n\t\tgoto err_power_put;\n\n\tret = ipa_config')
    if '#include <linux/delay.h>' not in t: t = t.replace('#include <linux/bug.h>', '#include <linux/bug.h>\n#include <linux/delay.h>', 1)
    assert '#include <linux/delay.h>' in t
open(p, 'w', encoding='utf-8', newline='\n').write(t)
print('ipa patch ok')
