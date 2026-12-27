import os, pty, struct, threading, time, unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from PyQt6.QtWidgets import QApplication
from PyQt6.QtCore import Qt
from PyQt6.QtTest import QTest
from PyQt6.QtGui import QImage
from mirror import Window, Worker, decode, capture, open_tty, bounds, identity

def sample():
    header=bytearray(66)
    struct.pack_into('<2sI4xIIiiHHII',header,0,b'BM',153666,66,40,320,-240,1,16,3,153600)
    struct.pack_into('<III',header,54,63488,2016,31)
    return b'#6153666'+header+b'\x00\xf8'*38400+b'\x1f\x00'*38400+b'\n'

class Tests(unittest.TestCase):
    def test_pixels(self):
        img=decode(sample())
        self.assertEqual(img.pixelColor(0,0).name(),'#ff0000')
        self.assertEqual(img.pixelColor(319,239).name(),'#0000ff')
    def test_bad(self):
        data=sample()
        for i in (0,6,8,10,18,26,30,38,62,-1):
            b=bytearray(data)
            b[i]^=1
            with self.assertRaises(ValueError): decode(bytes(b))
        with self.assertRaises(ValueError): decode(data[:-20])
    def test_id(self):
        for a in (b'NAN',b'OpenOSC,DS1052,other,1',b'Other,DS1052,S,1',b'OpenOSC,DS1052,S,0.24-bridge-dbg'):
            self.assertFalse(identity(a,'S'))
        self.assertTrue(identity(b'OpenOSC,DS1052,S,0.24.5-bridge-r2f\n','S'))
    def test_port(self):
        master,slave=pty.openpty()
        fd=open_tty(os.ttyname(slave))
        def write():
            self.assertEqual(os.read(master,99),b'DISP:DATA?\n')
            b=sample()
            for i in range(0,len(b),721):
                os.write(master,b[i:i+721])
        t=threading.Thread(target=write,daemon=True)
        t.start()
        try:
            self.assertEqual(capture(fd,threading.Event()).width(),320)
            t.join(1)
            os.close(master)
            with self.assertRaises(OSError):capture(fd,threading.Event())
        finally:os.close(fd);os.close(slave)
    def test_ui(self):
        app=QApplication.instance() or QApplication([])
        with TemporaryDirectory() as d:
            w=Window(Worker(None),Path(d))
            w.show()
            w.frame(decode(sample()))
            for k in 'BFTH':
                QTest.keyClick(w,getattr(Qt.Key,'Key_'+k))
            self.assertTrue(w.isFullScreen())
            self.assertTrue(w.windowFlags() & Qt.WindowType.WindowStaysOnTopHint)
            self.assertTrue(w.windowFlags() & Qt.WindowType.FramelessWindowHint)
            self.assertTrue(w.fps)
            QTest.keyClick(w,Qt.Key.Key_Escape)
            QTest.keyClick(w,Qt.Key.Key_3)
            app.processEvents()
            self.assertEqual((w.width(),w.height()),(960,720))
            self.assertEqual(bounds(1920,1080).getRect(),(240,0,1440,1080))
            QTest.keyClick(w,Qt.Key.Key_S)
            png=QImage(str(next(Path(d).glob('*.png'))))
            self.assertEqual(png.size(),w.image.size())
            self.assertEqual(png.pixelColor(0,0),w.image.pixelColor(0,0))
            w.close()

class Guards(unittest.TestCase):
    def test_no_write_on_rejected_probe(self):
        from unittest.mock import patch, mock_open
        from mirror import probe
        device=('S','/dev/ttyACM0','/dev/usbtmc4',Path('/no-usb'),"23")
        with patch('mirror.open_tty') as serial, patch('fcntl.ioctl'), \
                patch('builtins.open',mock_open(read_data=b'NAN\n')):
            with self.assertRaises(OSError):
                probe(device,True)
            serial.assert_not_called()

    def test_confirmation_needed(self):
        from unittest.mock import patch
        from mirror import probe
        with patch('mirror.open_tty') as serial:
            with self.assertRaises(PermissionError):
                probe(('S','/dev/ttyACM0',None,Path('/no-usb'),"23"),False)
            serial.assert_not_called()

    def test_reconnect_same_serial(self):
        from unittest.mock import patch
        device=('ABC','/dev/ttyACM0','/dev/usbtmc4',Path('/no-usb'),"23")
        worker=Worker(None)
        def read(fd,stop):
            if find.call_count == 1:
                raise OSError('unplugged')
            stop.set()
            return decode(sample())
        with patch('mirror.discover',return_value=device) as find, \
                patch('mirror.probe',return_value=12), patch('mirror.os.close'), \
                patch('mirror.capture',side_effect=read):
            worker.run()
            self.assertEqual([c.args[0] for c in find.call_args_list],[None,'ABC'])
