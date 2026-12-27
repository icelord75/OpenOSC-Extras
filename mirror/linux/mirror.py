#!/usr/bin/env python3
"""Linux viewer for the OpenOSC ZT703S display."""
import argparse
import fcntl
import os
import select
import struct
import sys
import threading
import time
import tty
from collections import deque
from datetime import datetime
from pathlib import Path

from PyQt6.QtCore import QRect, Qt, QThread, QTimer, pyqtSignal, QStandardPaths
from PyQt6.QtGui import QColor, QImage, QPainter, QFont
from PyQt6.QtWidgets import QApplication, QWidget, QMenu

VERSION = "0.1"
TITLE = f"OpenOSC Mirror {VERSION}"
FLAGS = Qt.WindowType
KEY = Qt.Key
HEADER = b'#6153666'
SIZE = len(HEADER) + 153666 + 1


def decode(packet):
    if len(packet) != SIZE or not packet.startswith(HEADER) or packet[-1:] != b'\n':
        raise ValueError("Incomplete SCPI block")
    if (struct.unpack_from('<2sI4xIIiiHHII', packet, 8) !=
            (b'BM', 153666, 66, 40, 320, -240, 1, 16, 3, 153600)
            or struct.unpack_from('<III', packet, 62) != (63488, 2016, 31)):
        raise ValueError("Unsupported BMP layout")
    # OpenOSC sends top-down RGB565. Detach from the temporary Python buffer.
    return QImage(packet[74:-1], 320, 240, 640, QImage.Format.Format_RGB16).copy()


def open_tty(path):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        tty.setraw(fd)
        return fd
    except BaseException:
        os.close(fd)
        raise


def capture(fd, stop):
    request = b'DISP:DATA?\n'
    if os.write(fd, request) != len(request):
        raise OSError("Incomplete request")
    deadline = time.monotonic() + 3
    data = bytearray()
    while len(data) < SIZE:
        if stop.is_set():
            raise InterruptedError()
        if time.monotonic() >= deadline:
            raise TimeoutError("Frame timeout")
        if not select.select([fd], [], [], .1)[0]:
            continue
        chunk = os.read(fd, SIZE - len(data))
        if not chunk:
            raise OSError("USB disconnected")
        data.extend(chunk)
        if data[:8] != HEADER[:len(data)]:
            raise ValueError("Screen busy or unavailable")
    return decode(bytes(data))


def identity(reply, serial):
    fields = reply.strip().split(b',')
    return (len(fields) == 4 and fields[0] == b'OpenOSC'
            and fields[2] == serial.encode() and b'-dbg' not in fields[3])


def discover(serial):
    found = []
    for port in Path('/sys/class/tty').glob('ttyACM*'):
        usb = (port/'device').resolve().parent
        try:
            if (usb/'manufacturer').read_text().strip() != 'OpenOSC':
                continue
            if (usb/'product').read_text().strip() != 'ZT703S Instruments':
                continue
            sn = (usb/'serial').read_text().strip()
            if not sn or (serial and sn != serial):
                continue
            tmc = next((p.name for p in Path('/sys/class/usbmisc').glob('usbtmc*')
                        if (p/'device').resolve().parent == usb), None)
            found.append((sn, '/dev/'+port.name, '/dev/'+tmc if tmc else None,
                          usb, (usb/'devnum').read_text()))
        except OSError:
            continue
    if len(found) != 1:
        raise OSError("Choose a device with --serial" if found else "Waiting for ZT703S")
    return found[0]


def probe(device, confirmed):
    sn, port, tmc, usb, generation = device
    # Never probe the CDC port with *IDN? as that could transmit on GEN.
    try:
        if not tmc:
            raise PermissionError()
        with open(tmc, 'r+b', buffering=0) as control:
            # Linux USBTMC_IOCTL_SET_TIMEOUT, milliseconds
            fcntl.ioctl(control, 0x40045b0a, struct.pack('I', 1300))
            control.write(b'*IDN?\n')
            if not identity(control.read(512), sn):
                raise OSError("SCPI unavailable · check Bridge is OFF")
    except PermissionError:
        if not confirmed:
            raise
    if (usb/'devnum').read_text() != generation:
        raise OSError("USB changed")
    fd = open_tty(port)
    try:
        if discover(sn) != device:
            raise OSError("USB changed")
        time.sleep(.12)
        return fd
    except BaseException:
        os.close(fd)
        raise


class Worker(QThread):
    picture = pyqtSignal(QImage)
    notice = pyqtSignal(str)

    def __init__(self, serial):
        super().__init__()
        self.serial = serial
        self.stop = threading.Event()
        self.resume = threading.Event()
        self.pending = None

    def run(self):
        while not self.stop.is_set():
            try:
                device = discover(self.serial)
                self.serial = device[0]
                try:
                    fd = probe(device, self.pending == device and self.resume.is_set())
                except PermissionError as err:
                    if err.filename == device[1]:
                        raise OSError("No permission for "+device[1]) from err
                    self.pending = device
                    self.notice.emit("No USBTMC access · confirm Bridge OFF with Enter")
                    self.resume.wait(.7)
                    continue
                finally:
                    self.resume.clear()
                self.pending = None
                try:
                    while not self.stop.is_set():
                        self.picture.emit(capture(fd, self.stop))
                finally:
                    os.close(fd)
            except (OSError, ValueError) as err:
                if self.stop.is_set():
                    break
                self.notice.emit(str(err) or "Reconnecting")
                self.stop.wait(.8)


def bounds(w, h):
    unit = min(w//4, h//3)
    return QRect((w-4*unit)//2, (h-3*unit)//2, 4*unit, 3*unit)


class Window(QWidget):
    def __init__(self, worker, folder):
        super().__init__()
        self.worker, self.folder = worker, folder
        self.setWindowTitle(TITLE)
        self.setMinimumSize(160, 120)
        self.resize(960, 720)
        self.image = QImage()
        self.status = "Waiting for ZT703S"
        self.fps = False
        self.times = deque(maxlen=12)
        self.setMouseTracking(True)
        self.hide_timer = QTimer(self, singleShot=True, interval=1600)
        self.hide_timer.timeout.connect(lambda: self.setCursor(Qt.CursorShape.BlankCursor))
        self.hide_timer.start()
        worker.picture.connect(self.frame)
        worker.notice.connect(self.offline)

    def offline(self, text):
        if text != self.status:
            print(text, file=sys.stderr, flush=True)
        self.status = text
        self.times.clear()
        self.image = QImage()
        self.update()

    def frame(self, image):
        if self.status:
            print("Live · 320 × 240", file=sys.stderr, flush=True)
        self.image = image
        self.status = ''
        self.times.append(time.monotonic())
        self.update()

    def paintEvent(self, event):
        p = QPainter(self)
        p.fillRect(self.rect(), QColor('#080d13'))
        if self.image.isNull():
            p.setPen(QColor('#72e3ce'))
            p.setFont(QFont('Sans Serif', 14, QFont.Weight.Bold))
            p.drawText(self.rect().adjusted(0,0,0,-70), Qt.AlignmentFlag.AlignCenter, TITLE)
            p.setPen(QColor('#e1e7ef'))
            p.setFont(QFont('Sans Serif', 11))
            p.drawText(self.rect().adjusted(12,0,-12,38),
                       Qt.AlignmentFlag.AlignCenter | Qt.TextFlag.TextWordWrap, self.status)
        else:
            p.setRenderHint(QPainter.RenderHint.SmoothPixmapTransform, False)
            p.drawImage(bounds(self.width(),self.height()), self.image)
            if self.fps and len(self.times)>1:
                fps = (len(self.times)-1)/(self.times[-1]-self.times[0])
                r = QRect(self.width()-100, 8, 92, 26)
                p.fillRect(r, QColor(0,0,0,235))
                p.setFont(QFont('Sans Serif', 11, QFont.Weight.Bold))
                p.setPen(QColor('#72e3ce'))
                p.drawText(r, Qt.AlignmentFlag.AlignCenter, f'{fps:.2f} FPS')
        p.end()

    def save(self):
        if self.image.isNull():
            return
        try:
            self.folder.mkdir(exist_ok=True, parents=True)
            path = self.folder / datetime.now().strftime('ZT703S-%Y%m%d-%H%M%S-%f.png')
            if not self.image.save(str(path), 'PNG'):
                raise OSError("PNG write failed")
            print(path, flush=True)
        except OSError as err:
            from PyQt6.QtWidgets import QMessageBox
            QMessageBox.warning(self, TITLE, str(err))

    def toggle(self, flag):
        state = self.windowState()
        self.setWindowFlag(flag, not bool(self.windowFlags() & flag))
        self.setWindowState(state)
        self.show()

    def action(self, key):
        if key in (KEY.Key_F11,KEY.Key_F):
            self.showNormal() if self.isFullScreen() else self.showFullScreen()
        elif key == KEY.Key_Escape:
            self.showNormal()
        elif key == KEY.Key_B:
            self.toggle(FLAGS.FramelessWindowHint)
        elif key == KEY.Key_T:
            self.toggle(FLAGS.WindowStaysOnTopHint)
        elif key == KEY.Key_H:
            self.fps = not self.fps
            self.update()
        elif key == KEY.Key_S:
            self.save()
        elif key == KEY.Key_Q:
            self.close()
        elif key in (KEY.Key_Return,KEY.Key_Enter) and self.worker.pending and self.status.startswith("No USBTMC"):
            self.worker.resume.set()
        elif KEY.Key_1 <= key <= KEY.Key_9:
            self.showNormal()
            scale = key - KEY.Key_0
            self.resize(320*scale,240*scale)

    def keyPressEvent(self, e):
        if not e.isAutoRepeat():
            self.action(e.key())

    def mouseMoveEvent(self, e):
        self.unsetCursor()
        self.hide_timer.start()

    def mousePressEvent(self, e):
        if (e.button() == Qt.MouseButton.LeftButton and not self.isFullScreen()
                and self.windowFlags() & FLAGS.FramelessWindowHint):
            self.windowHandle().startSystemMove()

    def mouseDoubleClickEvent(self, e):
        if e.button() == Qt.MouseButton.LeftButton:
            self.action(KEY.Key_F)

    def contextMenuEvent(self, e):
        self.hide_timer.stop()
        self.unsetCursor()
        m = QMenu(self)
        for title, key, checked in [
                ('Save PNG\tS',KEY.Key_S,None),
                ('Full screen\tF11',KEY.Key_F,self.isFullScreen()),
                ('Borderless\tB',KEY.Key_B,self.windowFlags() & FLAGS.FramelessWindowHint),
                ('Always on top\tT',KEY.Key_T,self.windowFlags() & FLAGS.WindowStaysOnTopHint),
                ('Show FPS\tH',KEY.Key_H,self.fps)]:
            item = m.addAction(title)
            item.setData(key.value)
            if checked is not None:
                item.setCheckable(True)
                item.setChecked(bool(checked))
            else:
                item.setEnabled(not self.image.isNull())
        zoom = m.addMenu('Scale')
        for i in range(1,10):
            zoom.addAction(f'{i}×   {320*i} × {240*i}').setData(KEY.Key_0+i)
        m.addSeparator()
        m.addAction('Quit\tQ').setData(KEY.Key_Q.value)
        selected = m.exec(e.globalPos())
        if selected:
            self.action(selected.data())
        m.deleteLater()
        self.hide_timer.start()

    def closeEvent(self, e):
        self.worker.stop.set()
        self.worker.resume.set()
        self.worker.wait()
        e.accept()


def main():
    cli = argparse.ArgumentParser(description=TITLE)
    cli.add_argument('--version', action='version', version=TITLE)
    cli.add_argument('--serial')
    cli.add_argument('--folder', type=Path)
    cli.add_argument('--scale', type=int, choices=range(1,10), default=3)
    for flag in ('borderless','top','fullscreen','fps'):
        cli.add_argument('--'+flag, action='store_true')
    args = cli.parse_args()
    # XWayland supports requesting topmost on KDE. Allow native Wayland explicitly.
    if os.getenv('DISPLAY'):
        os.environ.setdefault('QT_QPA_PLATFORM', 'xcb')
    app = QApplication([sys.argv[0]])
    app.setApplicationName(TITLE)
    pictures = QStandardPaths.writableLocation(QStandardPaths.StandardLocation.PicturesLocation)
    worker = Worker(args.serial)
    window = Window(worker,args.folder or Path(pictures or Path.home())/'OpenOSC Mirror')
    window.resize(args.scale*320,args.scale*240)
    window.fps = args.fps
    window.setWindowFlag(FLAGS.FramelessWindowHint,args.borderless)
    window.setWindowFlag(FLAGS.WindowStaysOnTopHint,args.top)
    window.showFullScreen() if args.fullscreen else window.show()
    worker.start()
    try:
        return app.exec()
    finally:
        worker.stop.set()
        worker.resume.set()
        worker.wait()


if __name__ == '__main__':
    sys.exit(main())
