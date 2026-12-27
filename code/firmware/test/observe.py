"""Read only PROBE counters on the chosen USB port. No raw logs or device commands."""
import re
import statistics
import sys
import time

import serial

port = sys.argv[1]
seconds = int(sys.argv[2])
stream = serial.Serial(port=None, baudrate=115200, timeout=.4, exclusive=True)
stream.port = port
stream.dtr = stream.rts = False
rows = []
loop_times = []
start = time.monotonic()
pattern = re.compile(rb"PROBE(?: -?[0-9]+){18}")

with stream:
    while time.monotonic() - start < seconds + 15:
        data = stream.read_until(size=210).strip()
        if re.fullmatch(rb"TIMING [0-9]+ [0-9]+", data):
            loop_times.append(int(data.split()[2]))
        if not pattern.fullmatch(data):
            if time.monotonic() - start > 10 and not rows:
                sys.exit("FAIL no PROBE frames")
            continue
        row = list(map(int, data.split()[1:]))
        if rows and (row[0] != rows[0][0] or row[1] <= rows[-1][1]):
            sys.exit("FAIL reboot or uptime reversal")
        rows.append(row)
        if len(rows)==14 and not any(r[11] for r in rows):
            sys.exit("FAIL no sensor baseline after seven seconds")
        if len(rows)==1:
            print("first frame", row[1:], flush=True)
        if len(rows)%120==0:
            print("reports / uptime ms / heap / PSRAM / cycles",len(rows),row[1],*row[13:16],flush=True)
        if row[1]-rows[0][1] >= seconds*1000:
            break

elapsed = (rows[-1][1]-rows[0][1])/1000
print("seconds",elapsed,"frames",len(rows),"last",rows[-1][1:])
if loop_times:
    print("longest loop per interval, median/max ms", statistics.median(loop_times),max(loop_times))
errors = []
if elapsed < seconds or len(rows)<seconds*110/60:
    errors.append("coverage")
for name,index in [("touch",11),("baseline",12),("heap",13),("PSRAM free",14)]:
    values=[r[index] for r in rows]
    print(name,min(values),statistics.median(values),max(values))
    if not min(values):
        errors.append(name)
    if index>=13 and len(rows)>180:
        change=statistics.median(values[-30:])-statistics.median(values[120:150])
        print("post-warmup delta",change)
        if change < -1024:
            errors.append(name+" decline")
if any(r[3]!=16777216 or not 7900000<=r[4]<=8388608 or r[5:9]!=[1]*4 for r in rows):
    errors.append("memory or peripheral init")
if any(r[16:]!=[0,0] for r in rows):
    errors.append("audio enables")
if not rows[-1][9]:
    errors.append("persistence pending reboot")
if rows[-1][10]<0:
    errors.append("radio scan")
if rows[-1][15]-rows[0][15] < int(seconds/5)-1:
    errors.append("test cycle count")
if errors:
    sys.exit("CHECK "+", ".join(errors))
print("PASS on-board probe")
