"""Experimental single-editor loopback SysEx bridge. No general MIDI note forwarding."""
import argparse
import socket
import time

HOST = '127.0.0.1'
SERVER = 45885
CLIENT = 45886

def valid(data):
    return 3 <= len(data) <= 4096 and data[0] == 240 and data[-1] == 247 and all(x < 128 for x in data[1:-1])

def program_messages(data):
    if len(data) != 9 or data[:5] != b'SY85P':
        return []
    kind, bank, slot, channel = data[5:]
    if kind > 1 or bank >= (2 if kind else 4) or slot >= 64 or not 1 <= channel <= 16:
        return []
    cc, pc = 0xb0 + channel - 1, 0xc0 + channel - 1
    return [[cc, 0, 0], [cc, 32, (64 if kind else 0) + 3*bank], [pc, slot]]

def preview_message(data):
    if len(data) != 8 or data[:5] != b'SY85N':
        return None
    channel, key, velocity = data[5:]
    if 1 <= channel <= 16 and key < 128 and 1 <= velocity < 128:
        return channel - 1, key, velocity
    return None

def run(args):
    import mido
    mido.set_backend('mido.backends.rtmidi')
    if args.list:
        print('Inputs:', mido.get_input_names(), '\nOutputs:', mido.get_output_names())
        return
    if not args.input or not args.output:
        raise SystemExit('Specify exact --input and --output names from --list')
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind((HOST, SERVER))
        sock.settimeout(0.02)
        with mido.open_input(args.input) as inp, mido.open_output(args.output) as out:
            print('MIDI ports open; waiting for editor', flush=True)
            deadline = 0
            preview = None
            preview_until = 0
            try:
                while True:
                    try:
                        data, addr = sock.recvfrom(4097)
                        if addr == (HOST, CLIENT):
                            if data == b'SY85?':
                                deadline = time.monotonic() + 2
                                sock.sendto(b'SY85!', addr)
                            elif time.monotonic() < deadline:
                                selection = program_messages(data)
                                if selection:
                                    for message in selection:
                                        out.send(mido.Message.from_bytes(message))
                                elif (note := preview_message(data)) is not None:
                                    if preview:
                                        out.send(mido.Message('note_off', channel=preview[0], note=preview[1]))
                                    preview = note
                                    out.send(mido.Message('note_on', channel=note[0], note=note[1], velocity=note[2]))
                                    preview_until = time.monotonic() + .45
                                elif valid(data):
                                    out.send(mido.Message.from_bytes(list(data)))
                    except socket.timeout:
                        pass
                    if preview and time.monotonic() >= preview_until:
                        out.send(mido.Message('note_off', channel=preview[0], note=preview[1]))
                        preview = None
                    for msg in inp.iter_pending():
                        if time.monotonic() < deadline:
                            data = bytes(msg.bytes())
                            if monitor_frame(data):
                                sock.sendto(data, (HOST, CLIENT))
            finally:
                if preview:
                    out.send(mido.Message('note_off', channel=preview[0], note=preview[1]))


def monitor_frame(data):
    if valid(data):
        return True
    return (bool(data) and 0x80 <= data[0] < 0xf0
            and len(data) == (2 if data[0] & 0xf0 in (0xc0, 0xd0) else 3)
            and all(x < 128 for x in data[1:]))

if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('--list', action='store_true')
    p.add_argument('--input')
    p.add_argument('--output')
    try:
        run(p.parse_args())
    except KeyboardInterrupt:
        pass
