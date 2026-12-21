"""Exercise the JCW generator independently of the upstream multi-resolution generator."""
import io, re, subprocess, sys, tempfile, unittest, zipfile, xml.etree.ElementTree as ET
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]

class Resources(unittest.TestCase):
    def test_ring_font_covers_english(self):
        atlas = (ROOT/'res/jcw-native/atlas.inc').read_text()
        rows = re.findall(r'^\{(\d+),(\d+),', atlas, re.M)
        covered = {(int(code), int(size)) for code, size in rows}
        for size in (12,13,14,15,16,17,18,20,23,25,29,31,35,43,73,76):
            for code in range(32, 127):
                self.assertIn((code, size), covered)

    def test_target(self):
        with tempfile.TemporaryDirectory() as d:
            cmd = [sys.executable, str(ROOT/'toolchain/jcw_resources.py'), d]
            self.assertEqual(subprocess.run(cmd).returncode, 0)
            first = {p.name:p.read_bytes() for p in Path(d).iterdir()}
            subprocess.run(cmd, check=True)
            self.assertEqual(first, {p.name:p.read_bytes() for p in Path(d).iterdir()})
            xml = ET.fromstring(first['GaugeApp.xml'])
            self.assertEqual(xml.find('.//entryButton').get('action'), '8')
            self.assertEqual(xml.find('.//hmiAction[@id="8"]').get('target'), '10')
            states = {s.get('id'):s for s in xml.iter('hmiState')}
            self.assertEqual(set(states), {'10','15','16','17','18','21'})
            for state, model in [('10','99'),('15','1099'),('16','2099'),('17','3099'),('21','4099')]:
                nodes = states[state].findall('./components/*')
                self.assertEqual([(x.tag,x.get('model')) for x in nodes], [('image',model)])
                self.assertEqual({p.get('id'):p.get('value') for p in nodes[0].iter('property')},
                    {'2':'false','3':'true','9':'1280','10':'480','20':'0','21':'0'})
            self.assertEqual([b.get('action') for b in states['10'].findall('./optionComponents/button')], ['8','11','13','14','23','19'])
            self.assertEqual([(c.tag,c.get('id'),c.get('model')) for c in states['10'].findall('./optionComponents/*')[5:]],
                [('separator','605',None),('button','615','85')])
            # Theme selector state 18: 1:1 raAction buttons without a credit footer
            theme_btns = states['18'].findall('./components/button')
            self.assertEqual([(b.get('action'), b.get('text')) for b in theme_btns],
                [('30','JCW Ring'),('31','BMW M4 GT4'),('32','F1 PCU-8D'),('33','WRC Rally1'),('34','Z JCW')])
            self.assertFalse(xml.findall('.//label'))
            self.assertIsNone(xml.find('.//textIdModel[@textId="251"]'))
            with zipfile.ZipFile(io.BytesIO(first['GaugeApp_ALL_Texts.zip'])) as z:
                for name in z.namelist():
                    rows = z.read(name).decode().splitlines()
                    text = '\n'.join(row for row in rows if not row.startswith('100000='))
                    self.assertNotRegex(text, r'[\u4e00-\u9fff]')
                    self.assertNotIn('Built By', text)
                    self.assertNotIn('Github.com', text)
                    self.assertIn('265=Theme', text)
            for name in ('jcw_draw.cpp', 'jcw_themes.cpp'):
                source = (ROOT/'src'/name).read_text()
                self.assertNotRegex(source, r'[\u4e00-\u9fff]')
                self.assertNotIn('Built By', source)
            # Global RHMI ID uniqueness across actions, models, events, states, components (excluding <property>)
            all_ids = [el.get('id') for el in xml.iter() if el.tag != 'property' and el.get('id') is not None]
            self.assertEqual(len(all_ids), len(set(all_ids)), f'duplicate RHMI IDs: {all_ids}')
            self.assertEqual([(x.get('id'),x.get('target')) for x in xml.iter('focusEvent')], [('90','10'),('92','15'),('93','16'),('94','17'),('95','21')])

if __name__ == '__main__': unittest.main()
