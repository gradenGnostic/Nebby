"""Export existing runtime measurements; counters are per frame-window, not per second."""
import json
import re

def parse_report(text,steady_after=0):
    windows=[];intervals={};memory=[];previous_staging=(0,0)
    for line in text.splitlines():
        if 'perf-report-json: ' in line:
            windows.append(json.loads(line.split('perf-report-json: ',1)[1]))
        m=re.search(r'perf: frame (\d+): interval avg ([\d.]+) ms.*?ab \d+/(\d+); world ([\d.]+) s',line)
        if m:
            frame,ms,n,world=map(float,m.groups())
            intervals[int(frame)]={'frame':int(frame),'frames':int(n),'seconds':ms*n/1000,'world_seconds':world}
        m=re.search(r'perf: frame (\d+): texture cache: (\d+) hits, (\d+) misses, (\d+) uploads, (\d+) re-uploads, (\d+) evictions, ([\d.]+) MiB resident',line)
        if m:
            frame,*values=m.groups();row=intervals.get(int(frame))
            if row:row.update(dict(zip(['hits','misses','uploads','reuploads','evictions','resident_mib'],map(float,values))))
        m=re.search(r'perf: frame (\d+): texture re-uploads \d+ \(([\d.]+) MiB',line)
        if m and int(m[1]) in intervals:intervals[int(m[1])]['reuploaded_mib']=float(m[2])
        m=re.search(r'perf: frame (\d+): exact texture source cache: (\d+) redundant uploads skipped, ([\d.]+) MiB saved, ([\d.]+) ms compared, ([\d.]+) MiB CPU snapshots',line)
        if m and int(m[1]) in intervals:
            intervals[int(m[1])].update(dict(zip(['redundant_skipped','saved_mib','compare_ms','snapshot_mib'],map(float,m.groups()[1:]))))
        m=re.search(r'mirror frame (\d+):.*?per frame: submits ([\d.]+), syncs ([\d.]+), upload ([\d.]+) MiB in ([\d.]+) ranges.*?tracking cpu ([\d.]+) ms',line)
        if m and int(m[1]) in intervals:
            intervals[int(m[1])].update(dict(zip(['submits_per_frame','syncs_per_frame','mirror_upload_mib_per_frame','mirror_ranges_per_frame','mirror_tracking_ms_per_frame'],map(float,m.groups()[1:]))))
        m=re.search(r'perf: frame (\d+):.*?render busy avg ([\d.]+) ms; replay avg ([\d.]+) ms;',line)
        if m and int(m[1]) in intervals:
            intervals[int(m[1])].update(render_busy_ms_per_frame=float(m[2]),replay_ms_per_frame=float(m[3]))
        m=re.search(r'perf: frame (\d+):.*?fence wait per frame: render thread ([\d.]+) ms, other threads ([\d.]+) ms;',line)
        if m and int(m[1]) in intervals:
            intervals[int(m[1])].update(render_fence_wait_ms_per_frame=float(m[2]),other_fence_wait_ms_per_frame=float(m[3]))
        m=re.search(r'perf: frame (\d+): gpu avg ([\d.]+) ms',line)
        if m and int(m[1]) in intervals:intervals[int(m[1])]['gpu_ms_per_frame']=float(m[2])
        m=re.search(r'ram working set ([\d.]+) MiB, private ([\d.]+) MiB',line)
        if m:memory.append(tuple(map(float,m.groups())))
        m=re.search(r'staging at frame (\d+): (\d+) reused, (\d+) created, (\d+) cached buffers ([\d.]+) MiB; totals since startup',line)
        if m:
            frame,reused,created,cached,mib=m.groups();totals=(int(reused),int(created))
            if int(frame) in intervals:
                intervals[int(frame)].update(staging_reused=max(0,totals[0]-previous_staging[0]),staging_created=max(0,totals[1]-previous_staging[1]),staging_cache_mib=float(mib))
            previous_staging=totals
    selected=[r for r in intervals.values() if r['world_seconds']>=steady_after and r['seconds']>0]
    duration=sum(r['seconds'] for r in selected)
    def rate(key):
        rows=[r for r in selected if key in r]
        seconds=sum(r['seconds'] for r in rows)
        return sum(r[key] for r in rows)/seconds if seconds else None
    def frame_average(key):
        rows=[r for r in selected if key in r]
        frames=sum(r['frames'] for r in rows)
        return sum(r[key]*r['frames'] for r in rows)/frames if frames else None
    rates={key+'_per_s':rate(key) for key in ['hits','misses','uploads','reuploads','evictions','reuploaded_mib','redundant_skipped','saved_mib']}
    rates['resident_mib_max']=max((r['resident_mib'] for r in selected if 'resident_mib' in r),default=None)
    rates['snapshot_mib_max']=max((r['snapshot_mib'] for r in selected if 'snapshot_mib' in r),default=None)
    return {'format':1,'frame_windows':windows,'steady_after_world_seconds':steady_after,'counter_sample_seconds':duration,
            'counter_sample_frames':sum(r['frames'] for r in selected),'textures':rates,
            'gpu_memory':{key:frame_average(key) for key in ['submits_per_frame','syncs_per_frame','mirror_upload_mib_per_frame','mirror_ranges_per_frame','mirror_tracking_ms_per_frame','gpu_ms_per_frame','render_fence_wait_ms_per_frame','other_fence_wait_ms_per_frame']},
            'cpu':{key:frame_average(key) for key in ['render_busy_ms_per_frame','replay_ms_per_frame']},
            'staging':{'reused_per_s':rate('staging_reused'),'created_per_s':rate('staging_created'),
                       'cached_mib_max':max((r['staging_cache_mib'] for r in selected if 'staging_cache_mib' in r),default=None)},
            'sampled_memory':{'max_rss_mib':max((r[0] for r in memory),default=None),'max_private_mib':max((r[1] for r in memory),default=None)},
            'notes':['Texture counters normalized by their actual frame-window duration.','RSS maxima are logged samples, not kernel peak RSS.','tail_1pct_fps is the reciprocal mean of the slowest 1%; legacy 1%low is reciprocal p99.']}
