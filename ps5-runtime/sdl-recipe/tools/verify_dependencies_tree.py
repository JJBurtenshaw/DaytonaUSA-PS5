# SPDX-License-Identifier: GPL-3.0-or-later
import hashlib,json,os
from pathlib import Path

def tree(root,rel):
    root=root.resolve(); base=root/rel
    if not base.is_dir() or base.is_symlink() or base.resolve()!=base: raise ValueError('Missing or redirected dependency tree: '+rel)
    rows={}
    for parent,dirs,files in os.walk(base,followlinks=False):
        for name in dirs+files:
            p=Path(parent)/name; key=p.relative_to(base).as_posix()
            if p.is_symlink():
                target=os.readlink(p); resolved=p.resolve()
                if not resolved.is_relative_to(root): raise ValueError('External dependency symlink: '+str(p))
                if os.path.isabs(target): target='@ROOT@/'+Path(target).relative_to(root).as_posix()
                rows[key]=['symlink',target]
            elif p.is_dir(): rows[key]=['directory']
            elif p.is_file():
                with p.open('rb') as f: rows[key]=['file',p.stat().st_size,hashlib.file_digest(f,'sha256').hexdigest()]
            else: raise ValueError('Special file: '+str(p))
    digest=hashlib.sha256(json.dumps(rows,sort_keys=True,separators=(',',':')).encode()).hexdigest()
    return dict(entries=len(rows),sha256=digest)

def verify_trees(root,lock,selection):
    trees=lock['extracted_trees']
    for name,entry in trees.items():
        if selection!='all' and selection!=name: continue
        actual=tree(root,entry['path'])
        if actual!={k:entry[k] for k in ('entries','sha256')}: raise ValueError(f'Extracted dependency tree mismatch: {name}: {actual}')
        print('PASS: extracted dependency tree',name,actual['entries'],'entries')
