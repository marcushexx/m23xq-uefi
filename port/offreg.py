"""Small wrapper around Windows' offline registry library (offreg.dll): edits hive files without loading them into the PC's registry."""
import ctypes as C, struct
o = C.WinDLL('offreg.dll'); H = C.c_void_p
def ck(r, w=''):
    if r: raise OSError(r, f'{w}: {C.FormatError(r)}')
class Hive:
    def __init__(s, path): s.h = H(); ck(o.OROpenHive(C.c_wchar_p(path), C.byref(s.h)), path)
    def key(s, p, create=False):
        k = H()
        if create:
            q = p.split('\\')
            for i in range(1, len(q) + 1):                              # ORCreateKey does not create missing parents
                ck(o.ORCreateKey(s.h, C.c_wchar_p('\\'.join(q[:i])), None, 0, None, C.byref(k), None), p)
                if i < len(q): o.ORCloseKey(k)
        else:
            r = o.OROpenKey(s.h, C.c_wchar_p(p), C.byref(k))
            if r: return None
        return k
    def get(s, p, v):
        t, n = C.c_uint32(), C.c_uint32()
        if o.ORGetValue(s.h, C.c_wchar_p(p), C.c_wchar_p(v), C.byref(t), None, C.byref(n)): return None
        b = C.create_string_buffer(n.value + 2); ck(o.ORGetValue(s.h, C.c_wchar_p(p), C.c_wchar_p(v), C.byref(t), b, C.byref(n)), p); d = b.raw[:n.value]
        if t.value == 4: return struct.unpack('<I', d)[0]
        if t.value in (1, 2): return d.decode('utf-16le').rstrip('\0')
        if t.value == 7: return d.decode('utf-16le').rstrip('\0').split('\0')
        return d
    def set(s, p, v, d, t=None):
        if isinstance(d, int): t, d = t or 4, struct.pack('<I', d)
        elif isinstance(d, str): t, d = t or 1, (d + '\0').encode('utf-16le')
        elif isinstance(d, list): t, d = 7, ('\0'.join(d) + '\0\0').encode('utf-16le')
        k = s.key(p, True); ck(o.ORSetValue(k, C.c_wchar_p(v), t or 3, d, len(d)), p + '\\' + v); o.ORCloseKey(k)
    def keys(s, p):
        k = s.key(p) if p else s.h; r = []; i = 0
        while k:
            b = C.create_unicode_buffer(300); n = C.c_uint32(300)
            if o.OREnumKey(k, i, b, C.byref(n), None, None, None): break
            r.append(b.value); i += 1
        return r
    def vals(s, p):
        k = s.key(p); r = []; i = 0
        while k:
            b = C.create_unicode_buffer(300); n = C.c_uint32(300)
            if o.OREnumValue(k, i, b, C.byref(n), None, None, None): break
            r.append(b.value); i += 1
        return {v: s.get(p, v) for v in r}
    def save(s, path): ck(o.ORSaveHive(s.h, C.c_wchar_p(path), 10, 0), path)
