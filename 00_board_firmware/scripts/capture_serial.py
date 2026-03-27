#!/usr/bin/env python3
import argparse
import sys
import time

import serial


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--device', required=True)
    ap.add_argument('--baud', type=int, default=115200)
    ap.add_argument('--duration', type=float, default=90.0)
    ap.add_argument('--output', required=True)
    args = ap.parse_args()

    end_time = time.time() + args.duration
    total = 0
    with serial.Serial(args.device, args.baud, timeout=0.2) as ser, open(args.output, 'wb') as f:
        while time.time() < end_time:
            data = ser.read(4096)
            if data:
                f.write(data)
                f.flush()
                total += len(data)
        sys.stderr.write(f'captured_bytes={total}\n')


if __name__ == '__main__':
    main()
