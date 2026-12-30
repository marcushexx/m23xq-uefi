#!/usr/bin/env python3
"""Translate the "I2C" part of DSDT.asl to C, so that test_usb.c can run it against the simulated charger."""
import re, sys
t = open(sys.argv[1], encoding='utf-8').read()
t = ''.join(t[t.index(f'// <{k}>'):t.index(f'// </{k}>')] for k in ('I2C', 'HOST'))
names = re.findall(r'Name \((\w+), (\w+)\)', t); out = ['#define ACPI uint64_t']
out += [f'static ACPI {n} = {v};' for n, v in names]
out += [f'static ACPI {n}({", ".join("ACPI Arg%d" % i for i in range(int(c))) or "void"});' for n, c in re.findall(r'Method \((\w+), (\d)', t)]
for l in t.splitlines():
    l = re.sub(r'//.*', '', l).rstrip(); s = l.strip()
    if not s or s.startswith(('Name (', 'Mutex (')): continue
    m = re.match(r'Method \((\w+), (\d), Serialized\)', s)
    if m:
        out.append(f'static ACPI {m[1]}({", ".join("ACPI Arg%d" % i for i in range(int(m[2]))) or "void"})'); first = True; continue
    if s == '{' and first: out.append('{ ACPI Local0 = 0, Local1 = 0, Local2 = 0, Local3 = 0, Local4 = 0;'); first = False; continue
    l = re.sub(r'\bIf\b', 'if', re.sub(r'\bElse\b', 'else', re.sub(r'\bWhile\b', 'while', re.sub(r'\bReturn\b', 'return', re.sub(r'\bBreak\b', 'break', l)))))
    l = re.sub(r'\{ (.*?) \}', r'{ \1; }', l)
    out.append(l if s[0] in '{}' or re.match(r'(If|While|Else)\b', s) else l + ';')
open(sys.argv[2], 'w').write('\n'.join(['#define Acquire(m, t) (assert(!m##_h), m##_h = 1)', '#define Release(m) (m##_h = 0)', 'static int I2CM_h;', '#define RD32 rdr', '#define WR32 wrr', '#define Stall(n) (us += (n))', '#define Sleep(n) (us += 1000 * (n))'] + out) + '\n')
