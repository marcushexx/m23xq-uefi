"""Offline registry settings for Windows 11 on the M23, and its boot entries. usage: make_w11_hives.py <dir with SYSTEM, SOFTWARE> <base BCD> (run on Windows)"""
import sys, os, uuid; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from offreg import *
d, base = sys.argv[1:]
def save(h, n):
    f = os.path.join(d, n)
    if os.path.exists(f): os.remove(f)
    h.save(f)
s = Hive(d + '\\SYSTEM'); S = 'ControlSet001\\'
s.set(S + 'Control\\BitLocker', 'PreventDeviceEncryption', 1)
s.set(S + 'Control\\Session Manager\\Power', 'HiberbootEnabled', 0)
save(s, 'SYSTEM.new')
w = Hive(d + '\\SOFTWARE'); w.set('Microsoft\\Windows\\CurrentVersion\\OOBE', 'BypassNRO', 1); save(w, 'SOFTWARE.new')   # setup without internet
b = Hive(base); g = lambda x: uuid.UUID(x).bytes_le; DISK = 'bd8d2530-4027-4a01-a8f6-f8d45b231f9b'; UD = '1b81e7e6-f50d-419b-a739-2aeef8da3335'
dev = bytes(16) + struct.pack('<4I', 6, 0, 0x48, 0) + g(UD) + bytes(8) + g(DISK) + bytes(16); assert len(dev) == 0x58
q = lambda v: struct.pack('<Q', v); ids = []
for n, (name, one) in enumerate((('Windows 11 (wszystkie rdzenie)', 0), ('Windows 11 (1 rdzen, bezpieczniej)', 1))):
    o = '{%s}' % uuid.uuid5(uuid.NAMESPACE_DNS, f'm23-w11-{n}'); ids.append(o); O = 'Objects\\' + o; b.set(O + '\\Description', 'Type', 0x10200003)
    e = {'11000001': dev, '21000001': dev, '12000002': '\\Windows\\system32\\winload.efi', '22000002': '\\Windows', '12000004': name, '12000005': 'pl-PL',
         '14000006': ['{6efb52bf-1766-41db-a6b3-0ee5eff72bd7}'], '16000009': b'\0', '16000048': b'\1', '250000c2': q(1), '250000e0': q(1), '250000f0': q(0), '26000091': b'\1', '260000b0': b'\0'}
    if one: e.update({'26000060': b'\1', '25000061': q(1)})
    for k, v in e.items(): b.set(f'{O}\\Elements\\{k}', 'Element', v)
M = 'Objects\\{9dea862c-5cdd-4e70-acc1-f32b344d4795}\\Elements\\'
b.set(M + '23000003', 'Element', ids[0]); b.set(M + '24000001', 'Element', ids); b.set('Description', 'KeyName', 'BCD00000000'); b.set('Description', 'System', 1); b.set('Description', 'TreatAsSystem', 1)   # setup: "File is not system store"
save(b, 'BCD.new')
