"""Validate R137 handoff, copy only the 31 runtime sprites."""
import argparse
import hashlib
import json
import re
from zipfile import ZipFile
from pathlib import Path

def install(package,root):
    systems={"blood_pool":"blood","afterglow":"glow","insight":"eye"}
    files={}
    with ZipFile(package) as archive:
        key,=[n for n in archive.namelist() if n.endswith("/sprites-index.json")]
        prefix=key[:-len("sprites-index.json")]
        for item in archive.read(prefix+"SHA256SUMS.txt").decode("utf-8-sig").splitlines():
            digest,name=item.split(None,1)
            if hashlib.sha256(archive.read(prefix+name)).hexdigest()!=digest:
                raise ValueError(name)
        for row in json.loads(archive.read(key))["sprites"]:
            group=systems[row["system"]]
            name=row["sprite"]
            if not re.fullmatch("[a-zA-Z0-9_]+",name):
                raise ValueError(name)
            image=archive.read(prefix+row["file"])
            if hashlib.sha256(image).hexdigest()!=row["sha256"]:
                raise ValueError(name)
            files[root/"extensions"/group/"assets"/(name+".png")]=image
    if len(files)!=31:
        raise ValueError("Expected 31 sprites")
    for path,image in files.items():
        path.parent.mkdir(parents=True,exist_ok=True)
        path.write_bytes(image)
    print("Verified",len(files),"sprites")

if __name__=="__main__":
    arg=argparse.ArgumentParser()
    arg.add_argument("package",type=Path)
    arg.add_argument("root",type=Path)
    options=arg.parse_args()
    install(options.package,options.root)
