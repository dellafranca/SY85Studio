import unittest
from bridge import valid, program_messages, monitor_frame
class Frames(unittest.TestCase):
    def test_valid(self):
        self.assertTrue(valid(bytes([240,67,247])))
    def test_invalid(self):
        for data in (b'', bytes([240,247]), bytes([144,60,100]), bytes([240,128,247]), bytes([240])+bytes(4095)+bytes([247])):
            self.assertFalse(valid(data))
    def test_monitor(self):
        for data in (bytes([144,60,100]), bytes([192,12]), bytes([176,32,9])):
            self.assertTrue(monitor_frame(data))
            self.assertFalse(valid(data))
        for data in (bytes([248]), bytes([254]), bytes([192,12,1])):
            self.assertFalse(monitor_frame(data))
    def test_select(self):
        self.assertEqual(program_messages(b'SY85P'+bytes([0,3,62,1])), [[176,0,0],[176,32,9],[192,62]])
        self.assertEqual(program_messages(b'SY85P'+bytes([1,1,63,16])), [[191,0,0],[191,32,67],[207,63]])
    def test_bad_select(self):
        for x in ([2,0,0,1],[1,2,0,1],[0,4,0,1],[0,0,64,1],[0,0,0,0],[0,0,0,17]):
            self.assertEqual(program_messages(b'SY85P'+bytes(x)), [])
        self.assertEqual(program_messages(b'SY85P'), [])
if __name__ == '__main__': unittest.main()
