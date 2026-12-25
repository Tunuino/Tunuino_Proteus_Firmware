import ctypes, pathlib, struct, zlib
out = pathlib.Path('out')
boot = (out/'boot.bin').read_bytes()
app = (out/'app.bin').read_bytes()
app += b'\xff'*(-len(app)%4)
assert len(boot)<=32768 and len(app)<=97792
for data,start in [(boot,0x08000000),(app,0x08008200)]:
    v=struct.unpack_from('<107I',data)
    assert v[0]==0x2002fff0
    for i in [1,15,83]:
        assert v[i]&1 and start+428<=v[i]<start+len(data) and v[i]!=v[2]
header=struct.pack('<8s5I',b'TNF42707',1,0x08008200,len(app),zlib.crc32(app),0x000118)
header+=struct.pack('<I',zlib.crc32(header))
package=header.ljust(512,b'\xff')+app
validate=ctypes.CDLL('./package.so').image_valid
validate.argtypes=[ctypes.c_char_p,ctypes.c_size_t]
assert validate(package,len(package))
for pos in [0,7,8,12,16,20,24,28,32,511,512,516,len(package)-1]:
    bad=bytearray(package)
    bad[pos]^=1
    assert not validate(bytes(bad),len(bad))
for n in [0,1,511,512,516,len(package)-1]:
    assert not validate(package,n)
for pos,value in [(0,0x20040000),(4,0x08000001),(4,0x08008200),(332,0)]:
    bad=bytearray(package)
    struct.pack_into('<I',bad,512+pos,value)
    struct.pack_into('<I',bad,20,zlib.crc32(bad[512:]))
    struct.pack_into('<I',bad,28,zlib.crc32(bad[:28]))
    assert not validate(bytes(bad),len(bad))
for n in range(0,len(package),512):
    partial=package[:n].ljust(len(package),b'\xff')
    assert not validate(partial,len(partial))
assert not validate(b'\xff'*4+package[4:],len(package))
print('PASS: targets, interrupted writes, corruption, vectors, sizes and checksums')
(out/'Tunuino-Proteus-0.1.24.firmware').write_bytes(package)
combined=boot.ljust(32768,b'\xff')+package
(out/'Proteus-F427-v07-first-install.bin').write_bytes(combined)
