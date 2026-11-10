"""Selective, reproducible generated-code compiler experiments. Never edits guest C."""
import json

def generated_optimization(project,platform,source):
    manifest=project/'optimization.json'
    if not manifest.is_file():return None
    data=json.loads(manifest.read_text())
    if data.get('format')!=1:raise RuntimeError('Unsupported Pokopia optimization manifest format')
    value=data.get(platform,{}).get('generated',{}).get(source.name)
    if value is not None and value not in ('-O1','-O2','-O3','-Os'):
        raise RuntimeError('Unsupported selective optimization for '+source.name)
    return value
