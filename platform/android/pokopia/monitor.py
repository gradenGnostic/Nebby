#!/usr/bin/env python3
"""Capture real Android RSS/PSS separately from virtual reservations during boot."""
from pathlib import Path
import json,subprocess,time,sys
root=Path(__file__).resolve().parents[3];out=root/'evidence/pokopia-android'/('memory-'+(sys.argv[1] if len(sys.argv)>1 else 'latest')+'.jsonl')
duration=float(sys.argv[2]) if len(sys.argv)>2 else 45
interval=1.0 if duration>45 else .1
start=time.monotonic();last='';seen=False
with out.open('w') as f:
 while time.monotonic()-start<duration:
  pid=subprocess.run(['adb','shell','pidof','com.nebby.moon.debug:pokopia'],capture_output=True,text=True).stdout.strip()
  row={'seconds':round(time.monotonic()-start,3),'pid':pid}
  if pid:
   seen=True
   row['proc']=subprocess.run(['adb','shell','run-as','com.nebby.moon.debug','sh','-c',"'cat /proc/"+pid+"/status /proc/"+pid+"/smaps_rollup'"],capture_output=True,text=True).stdout
  f.write(json.dumps(row)+'\n');f.flush()
  if seen and not pid:break
  time.sleep(interval)
