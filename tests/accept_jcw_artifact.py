#!/usr/bin/env python3
"""Independent offline acceptance for the delivered JCW tar (never executes its code).
Usage: python3 tests/accept_jcw_artifact.py /path/to/package.tar
"""
import hashlib
import struct
import sys
import tarfile
import xml.etree.ElementTree as ET
from pathlib import Path, PurePosixPath


def require(ok, why):
    if not ok:
        raise ValueError(why)


def audit(path):
    with tarfile.open(path) as tar:
        payload = {}
        for m in tar:
            p = PurePosixPath(m.name)
            require(not p.is_absolute() and '..' not in p.parts, f'unsafe archive path {p}')
            require(m.isfile() or m.isdir(), f'unexpected type: {p}')
            if m.isfile():
                require(p.name not in payload, f'ambiguous basename: {p.name}')
                stream = tar.extractfile(m)
                if stream is None:
                    raise ValueError(f'unreadable member: {p}')
                with stream:
                    payload[p.name] = stream.read()
        for name in ['GaugeApp.xml', 'libGaugeApp.so', 'GaugeApp.manifest']:
            require(name in payload, f'missing {name}')
        xml = ET.fromstring(payload['GaugeApp.xml'])
        entries = xml.findall('.//entryButton')
        require(len(entries) == 1 and entries[0].get('action') == '8', 'home entry must use action 8')
        actions = {a.get('id'): a.get('target') for a in xml.iter('hmiAction')}
        require(actions.get('8') == '10', 'home must target state 10')
        states = {s.get('id'): s for s in xml.iter('hmiState')}
        require(set(states) == {'10','15','16','17','18','21'}, f'unexpected native states: {list(states)}')
        targets = {actions.get(b.get('action')) for b in states['10'].findall('./optionComponents/button')}
        require({'10','15','16','17','18','21'} <= targets, 'OPTION menu does not expose all five pages + theme menu by native actions')
        opt_tail = [(c.tag, c.get('id'), c.get('model')) for c in states['10'].findall('./optionComponents/*')[5:]]
        require(opt_tail == [('separator','605',None), ('button','615','85')], f'unexpected OPTION footer: {opt_tail}')
        theme_actions = [b.get('action') for b in states['18'].findall('./components/button')]
        require(theme_actions == ['30','31','32','33','34'], f'unexpected theme selector buttons: {theme_actions}')
        all_ids = [el.get('id') for el in xml.iter() if el.tag != 'property' and el.get('id') is not None]
        require(len(all_ids) == len(set(all_ids)), f'duplicate global RHMI IDs in GaugeApp.xml')
        for state, model in [('10','99'),('15','1099'),('16','2099'),('17','3099'),('21','4099')]:
            require(any(i.get('model') == model for i in states[state].findall('./components/image')), f'missing image sink: {state}/{model}')
        so = payload['libGaugeApp.so']
        require(so[:6] == b'\x7fELF\x01\x01', 'not ELF32 little-endian')
        require(struct.unpack_from('<HH', so, 16) == (3,40), 'not ARM shared object')
        flags = struct.unpack_from('<I', so, 36)[0]
        require(flags & 0x400 and not flags & 0x200, 'not ARM hard-float ABI')
        require(b'pluginAppInfo\0' in so, 'pluginAppInfo missing')
    print('PASS: archive paths; 5 native pages + clean OPTION menu; entry 8 -> 10; five XML render sinks; ELF32 ARM hard-float.')
    print('sha256', hashlib.sha256(path.read_bytes()).hexdigest(), path)


if __name__ == '__main__':
    try:
        audit(Path(sys.argv[1]))
    except (IndexError, OSError, ValueError, tarfile.TarError, ET.ParseError) as exc:
        sys.exit(f'FAIL: {exc}')
