"""Run against an explicitly prepared private scratch installation."""
import sys
from pathlib import Path
from bridge import *
import unittest

class RoundTrip(unittest.TestCase):
    def test_real_transfer(self):
        box=(1053,1028,1056,1035,6,8)
        path=base/'Source/global_dash.otbm'
        def snapshot():
            return {p:hashlib.sha256(p.read_bytes()).digest() for d in ['Base','Source','Dash']
                    for p in (base/d).rglob('*') if p.is_file()}
        before=snapshot()
        job=plan(base,path,box)
        src,dst,rows,result,notes=job
        self.assertEqual(len(rows),96)
        self.assertTrue(len(result[0])>len(result[1])>0)
        self.assertGreater(len(result[2]),0)
        with self.assertRaisesRegex(ValueError,'Vượt biên'):
            stage(base,job,box,(30,30,15))
        with self.assertRaisesRegex(ValueError,'Đích đã có'):
            stage(base,job,box,(1006,1014,7))
        out=stage(base,job,box,(30,30,5))
        print(out)
        c=Catalog(out/'Client',False)
        self.assertEqual(c.count,dst.count+len(result[2]))
        for sid,row in dst.rows.items():
            self.assertEqual(c.rows[sid],row)
        for cid,value in dst.items.items():
            self.assertEqual(c.items[cid],value)
        after=tiles((out/'map/poke.otbm').read_bytes(),(30,30,33,37),range(5,8))
        self.assertEqual(after,mapped(rows,result[0],box[:4],6,(30,30,5)))
        self.assertEqual({z for x,y,z in after},{5,6,7})
        for file in (base/'Base/map').iterdir():
            if file.name!='poke.otbm':
                self.assertEqual(file.read_bytes(),(out/'map'/file.name).read_bytes())
        old=dst.count
        dst.offsets+=tuple([0]*(65535-old))
        dst.count=65535
        with self.assertRaisesRegex(ValueError,'Hết ID sprite'):
            convert(src,dst,set(result[0]),Counter())
        dst.count=old
        self.assertEqual(before,snapshot())

    def test_escape(self):
        b=bytes(range(256))
        self.assertEqual(raw(b'\xfe'+escape(b),0,len(escape(b))+1),b)

    def test_unknown(self):
        with self.assertRaisesRegex(ValueError,'Chỉ chọn'):
            plan(base,base/'not-source.otbm',(0,0,0,0,1,2))

if __name__=='__main__':
    base=Path(sys.argv.pop(1)).resolve()
    unittest.main()
