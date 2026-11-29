#!/usr/bin/env python3
"""Netlify: build static update portal from ZIPs in repository root."""
import hashlib, json, re, shutil, stat, zipfile, os
from datetime import datetime, timezone
from pathlib import Path, PurePosixPath
from urllib.parse import quote
from urllib.request import Request, urlopen
from urllib.error import HTTPError
ROOT=Path(__file__).resolve().parent
OUT=ROOT/'dist'
PAT=re.compile(r'^Proton_Preview(\d+)_V(\d+(?:[._]\d+)*)(?:_[^/]+)?\.zip$',re.I)
MAX_TOTAL=512*1024*1024; MAX_FILE=96*1024*1024

def identify(p):
    m=PAT.fullmatch(p.name)
    if not m: return None
    nums=tuple(int(n) for n in re.split(r'[._]',m[2]))
    return ((int(m[1]),nums), f'Preview {m[1]} V'+'.'.join(map(str,nums)))
def digest(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1024*1024),b''): h.update(b)
    return h.hexdigest()
def safe_path(n):
    raw=n.rstrip('/')
    if not raw or '\\' in n or '\x00' in n or raw.startswith('/') or any(x in ('','.','..') or ':' in x for x in raw.split('/')):
        raise ValueError(f'Caminho inseguro: {n!r}')
    return PurePosixPath(raw)
def unpack(p,target):
    files=[]; seen=set()
    with zipfile.ZipFile(p) as z:
        entries=z.infolist()
        if len(entries)>15000 or sum(i.file_size for i in entries)>MAX_TOTAL: raise ValueError('ZIP excede limites de extração')
        for i in entries:
            name=safe_path(i.filename)
            if stat.S_ISLNK(i.external_attr >> 16): raise ValueError('Links simbólicos não permitidos')
            if i.is_dir(): continue
            if i.file_size>MAX_FILE or str(name) in seen: raise ValueError(f'Arquivo inválido: {name}')
            seen.add(str(name)); dst=target.joinpath(*name.parts); dst.parent.mkdir(parents=True,exist_ok=True)
            with z.open(i) as src,dst.open('wb') as dest: shutil.copyfileobj(src,dest)
            files.append({'path':str(name),'size':i.file_size,'url':'source/'+quote(str(name),safe='/')})
    return sorted(files,key=lambda x:x['path'].lower())
def fetch_release_apk(source, target):
    # Convention: V47 (or V47.1), with exactly the same filename stem as ZIP.
    version=identify(source)[0][1]
    tag='V'+'.'.join(map(str,version))
    url='https://github.com/wkaique266-hub/Protonengine/releases/download/'+quote(tag,safe='')+'/'+quote(target.name,safe='')
    try:
        response=urlopen(Request(url,headers={'User-Agent':'Proton-Netlify-Build/1.0','Accept-Encoding':'identity'}),timeout=60)
    except HTTPError as e:
        if e.code==404:
            print('APK ainda não publicado em '+url); return False
        raise
    try:
        with response, target.open('wb') as dest:
            total=0
            while True:
                data=response.read(1024*1024)
                if not data: break
                total+=len(data)
                if total>MAX_TOTAL: raise ValueError('APK excede limites')
                dest.write(data)
        print('APK obtido do GitHub Releases: '+target.name)
        return True
    except Exception:
        target.unlink(missing_ok=True)
        raise

def main():
    versions=[(identify(p),p) for p in ROOT.iterdir() if p.is_file() and identify(p)]
    if not versions: raise SystemExit('Nenhum Proton_PreviewXX_VXX_*.zip na raiz do repositório.')
    versions.sort(key=lambda x:(x[0][0],x[1].name),reverse=True)
    if OUT.exists(): shutil.rmtree(OUT)
    OUT.mkdir(); (OUT/'packages').mkdir()
    shutil.copy2(ROOT/'index.html',OUT/'index.html')
    releases=[]; apk_error=None
    for (_,label),p in versions:
        shutil.copy2(p,OUT/'packages'/p.name)
        apk=p.with_suffix('.apk')
        apk_info=None
        # Only mirror newest remote APK; older root APKs still work.
        try:
            if not apk.is_file() and p==versions[0][1]:
                remote=OUT/'packages'/apk.name
                if fetch_release_apk(p,remote): apk=remote
                else: apk_error='APK da versão mais recente não encontrado no GitHub Releases.'
            if apk.is_file():
                if not re.fullmatch(r'Proton_Preview[0-9]+_V[0-9]+(?:[._][0-9]+)*(?:_[A-Za-z0-9._-]+)?\.apk',apk.name): raise ValueError('Nome APK incompatível com atualizador Android')
                if not 0<apk.stat().st_size<=MAX_TOTAL: raise ValueError('APK excede limites')
                with zipfile.ZipFile(apk) as a:
                    if not {'AndroidManifest.xml','classes.dex'}.issubset(a.namelist()): raise ValueError('APK incompleto: '+apk.name)
                    if a.testzip() is not None: raise ValueError('APK corrompido')
                if apk != OUT/'packages'/apk.name: shutil.copy2(apk,OUT/'packages'/apk.name)
                apk_info={'name':apk.name,'size':apk.stat().st_size,'sha256':digest(apk),'url':'packages/'+quote(apk.name)}
        except Exception as e:
            (OUT/'packages'/p.with_suffix('.apk').name).unlink(missing_ok=True)
            print('AVISO: falha ao espelhar APK '+p.name+': '+str(e),flush=True)
            if p==versions[0][1]: apk_error='Falha ao espelhar APK: '+str(e)[:250]
        releases.append({'version':label,'name':p.name,'size':p.stat().st_size,'sha256':digest(p),'url':'packages/'+quote(p.name),'apk':apk_info})
    files=unpack(versions[0][1],OUT/'source')
    manifest={'schema':1,'repository':'https://github.com/wkaique266-hub/Protonengine','latest':releases[0],'versions':releases,'source':{'version':releases[0]['version'],'count':len(files),'size':sum(i['size'] for i in files),'files':files}}
    manifest['build']={'commit':os.getenv('COMMIT_REF','local'),'published_at':datetime.now(timezone.utc).isoformat()}
    if apk_error: manifest['apk_error']=apk_error
    (OUT/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
    (OUT/'_headers').write_text('/\n  Cache-Control: no-cache\n/index.html\n  Cache-Control: no-cache\n/manifest.json\n  Cache-Control: no-store\n/source/*\n  Content-Security-Policy: sandbox; default-src \'none\'\n  X-Content-Type-Options: nosniff\n/*\n  X-Content-Type-Options: nosniff\n  Referrer-Policy: no-referrer\n',encoding='utf-8')
    print(f"Publicado {releases[0]['version']}: {len(files)} arquivos; {len(releases)} versões.")
if __name__=='__main__': main()
