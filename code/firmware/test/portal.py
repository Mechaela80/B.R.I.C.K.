"""Check only the portal fixture's fixed numeric result line. Opening USB can reset the S3."""
import sys
import time
import serial

expected = {
    "saved note and mute survive reboot": 1,
    "HTML status": 200,
    "HTML body": 1,
    "setup": 200,
    "setup flag": 1,
    "anonymous rejection": 401,
    "digest challenge": 1,
    "authenticated request": 200,
    "invalid JSON": 400,
    "invalid settings": 400,
    "stale revision": 409,
    "wait for tap": 202,
    "mismatched confirmation": 409,
    "save notebook": 200,
    "revision advanced": 409,
    "export pending": 202,
    "export": 200,
    "export contents": 1,
    "save mute": 1,
}
device = serial.Serial(port=None, baudrate=115200, timeout=.5, exclusive=True)
device.port = sys.argv[1]
device.dtr = device.rts = False
with device:
    deadline = time.monotonic()+35
    while time.monotonic()<deadline:
        row = device.read_until(size=200).split()
        if not row or row[0]!=b"PORTAL":
            continue
        if len(row) != len(expected)+1:
            sys.exit("FAIL incomplete fixture results")
        failures = []
        for (name, target), observed in zip(expected.items(), row[1:]):
            if int(observed) != target:
                failures.append(f"{name} expected {target} got {int(observed)}")
        if failures:
            sys.exit("CHECK " + ", ".join(failures))
        print("PASS",len(expected),"portal and NVS checks")
        break
    else:
        sys.exit("FAIL no portal fixture report")
