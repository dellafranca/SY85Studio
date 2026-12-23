import unittest, struct
from probe import inspect
class ProbeTests(unittest.TestCase):
    def fixture(self):
        h=bytearray(1024);h[:10]=b'SY80 WAVE1';h[31:34]=(3).to_bytes(3,'big');return bytes(h)+struct.pack('>4h',100,200,300,400)+b'abc'
    def test_count_tail(self):
        r=inspect(self.fixture());self.assertEqual(r['candidate_count'],4);self.assertEqual(r['tail_nonzero'],3)
    def test_truncated(self):
        with self.assertRaises(ValueError):inspect(self.fixture()[:1029])
    def test_bad_magic(self):
        with self.assertRaises(ValueError):inspect(bytes(1024))
if __name__=='__main__':unittest.main()
