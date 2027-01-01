"""Package private Maxwell data separately from the public Pages build."""
from pathlib import Path
import argparse
import json
import base64
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT/'dist'

def package(directory):
    data = {}
    for key in ('P1','P2n','P3','P4'):
        file = directory/(key+'.json')
        payload = file.read_bytes()
        j = json.loads(payload)
        assert j['system']=='maxwell' and len(j['parameters']['material']['checkpoints'])==j['steps']
        data[file.name] = payload
    script = "Module.preRun=[function(){FS.mkdir('/examples');"
    for name,payload in data.items():
        code = base64.b64encode(payload).decode('ascii')
        script += f"FS.writeFile('/examples/{name}',Uint8Array.from(atob('{code}'),c=>c.charCodeAt(0)));"
    script += "}];"
    page = (DIST/'ODSAT.html').read_text(encoding='utf8')
    assert page.count('Module.wasmBinary=Uint8Array.from')==1
    local = page.replace('Module.wasmBinary=Uint8Array.from',script+'Module.wasmBinary=Uint8Array.from')
    (DIST/'ODSAT-Research.html').write_text(local,encoding='utf8')
    with ZipFile(DIST/'ODSAT-Windows-x64.zip') as windows, ZipFile(DIST/'ODSAT-Research.zip','w',compression=ZIP_DEFLATED) as archive:
        for item in windows.namelist():
            archive.writestr(item,windows.read(item))
        for name,payload in data.items():
            archive.writestr('examples/'+name,payload)
        archive.write(ROOT/'scripts/maxwell_forward.py','maxwell_forward.py')
        archive.write(ROOT/'README.md','README.md')
        if (directory/'report.json').is_file():
            archive.write(directory/'report.json','report.json')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('directory',type=Path,help='Directory containing converted P1, P2n, P3 and P4 JSON files')
    package(parser.parse_args().directory)
