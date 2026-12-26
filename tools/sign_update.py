"""Offline release signing. Keep .work/ota-signing.pem private and backed up."""
from pathlib import Path
import argparse,struct,os
from cryptography.hazmat.primitives import serialization as enc, hashes
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.exceptions import InvalidSignature
root=Path(__file__).resolve().parents[1]
key=root/'.work/ota-signing.pem'
header=root/'src/ota_key.h'
def publish(sk):
    der=sk.public_key().public_bytes(enc.Encoding.DER,enc.PublicFormat.SubjectPublicKeyInfo)
    code='#pragma once\nstatic const uint8_t OtaKey[]={'+','.join(map(str,der))+'};\n'
    if header.exists() and header.read_text()!=code:raise RuntimeError('Unexpected signing key')
    if not header.exists():header.write_text(code,encoding='ascii')
def main():
    a=argparse.ArgumentParser()
    a.add_argument('--init',action='store_true')
    args=a.parse_args()
    if args.init and not key.exists():
        if header.exists():raise RuntimeError('Recover the original signing key first')
        sk=ec.generate_private_key(ec.SECP256R1())
        key.parent.mkdir(exist_ok=True)
        with key.open('xb') as f:f.write(sk.private_bytes(enc.Encoding.PEM,enc.PrivateFormat.PKCS8,enc.NoEncryption()))
        os.chmod(key,0o600)
    sk=enc.load_pem_private_key(key.read_bytes(),password=None)
    publish(sk)
    if args.init:return
    app=(root/'firmware/Tab5-Word-Isle.app.bin').read_bytes()
    import re
    version=int(re.search('ReleaseID=(\\d+)',(root/'src/ota3.h').read_text('utf8')).group(1))
    msg=app+struct.pack('<I',version)
    sig=sk.sign(msg,ec.ECDSA(hashes.SHA256()))
    sk.public_key().verify(sig,msg,ec.ECDSA(hashes.SHA256()))
    try:sk.public_key().verify(sig,b'x'+msg[1:],ec.ECDSA(hashes.SHA256()))
    except InvalidSignature:pass
    else:raise RuntimeError('Signing test failed')
    (root/'firmware/Word-Isle.wiu').write_bytes(msg+sig+bytes([len(sig)]))
    print('Signed Tab5 OTA build',version)
if __name__=='__main__':main()
