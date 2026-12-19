"""Package only the artifacts of the current release, preserving macOS links."""
from pathlib import Path
import sys, shutil, subprocess, zipfile, tempfile
root,platform=sys.argv[1:]
assert platform in ['Linux-x86_64','Windows-x64','macOS-arm64']
src=Path(root)/'Keyless_artefacts/Release'
dst=Path('dist')/f'KEYLESS-0.6.2-{platform}.zip'
dst.parent.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory() as tmp:
    base=Path(tmp)/'KEYLESS'
    base.mkdir()
    names=['VST3/KEYLESS.vst3']
    if platform=='macOS-arm64':
        names+=['AU/KEYLESS.component','Standalone/KEYLESS.app']
    else:
        names+=['Standalone/KEYLESS.exe' if platform=='Windows-x64' else 'Standalone/KEYLESS']
    for name in names:
        f=src/name
        if f.is_dir():shutil.copytree(f,base/f.name,symlinks=True)
        else:shutil.copy2(f,base/f.name)
    for name in ('INSTALL.md','RELEASE.md','LICENSE'):
        if Path(name).is_file():shutil.copy2(name,base/name)
    shutil.copytree('licenses',base/'licenses')
    source=base/"Source"
    source.mkdir()
    for name in ("CMakeLists.txt","README.md","RELEASE.md","INSTALL.md","LICENSE","macos.sh","windows.ps1","package.py","ENGINE.md","PHASE05B.md",".gitignore"):
        shutil.copy2(name,source/name)
    for name in ("src","tests","licenses",".github","reports"):
        shutil.copytree(name,source/name,ignore=shutil.ignore_patterns("__pycache__","*.pyc"))
    if platform=='macOS-arm64':
        subprocess.run(['ditto','-c','-k','--keepParent',str(base),str(dst)],check=True)
    else:
        with zipfile.ZipFile(dst,'w',zipfile.ZIP_DEFLATED) as archive:
            for f in sorted(base.rglob('*')):
                if f.is_file():archive.write(f,f.relative_to(tmp))
with zipfile.ZipFile(dst) as z:
    assert z.testzip() is None
print(dst)
