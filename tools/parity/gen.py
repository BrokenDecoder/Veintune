import sys, types, random, json, importlib.util
from pathlib import Path
up=Path(sys.argv[1]); sys.path.insert(0,'stubs')
def pkg(n):
    m=types.ModuleType(n); m.__path__=[]; sys.modules[n]=m; return m
for n in ['spotdl','spotdl.types','spotdl.utils']: pkg(n)
m=types.ModuleType('spotdl.utils.spotify'); m.SpotifyClient=None; sys.modules[m.__name__]=m
m=types.ModuleType('spotdl.utils.logging'); m.MATCH=5; sys.modules[m.__name__]=m
def load(n,f):
    s=importlib.util.spec_from_file_location(n,up/f); m=importlib.util.module_from_spec(s); sys.modules[n]=m; s.loader.exec_module(m); return m
song=load('spotdl.types.song','spotdl/types/song.py'); res=load('spotdl.types.result','spotdl/types/result.py')
fm=load('spotdl.utils.formatter','spotdl/utils/formatter.py'); mt=load('spotdl.utils.matching','spotdl/utils/matching.py')
R=random.Random(7)
W="Wasted Love Me With Or Without You Song Title Alpha Bravo Night 10,000 Don't Don’t Déjà Vu Live Remix Under".split()
A=["LUCØ","Alice Gray","DJ Khalid","Khalid","Queen","David Bowie","Drake","Drake Bell","A$AP Rocky","ASAP Rocky","Alpha","Alpha Bravo","Beyoncé","X Ambassadors"]
def name(): return ' '.join(R.choice(W) for _ in range(R.randint(1,4)))
cases=[]
for i in range(3000):
    n=name(); ar=R.sample(A,R.randint(1,4))
    if R.random()<.15: n+=f" (feat. {ar[-1]})"
    s=song.Song.from_missing_data(name=n,artists=ar,artist=ar[0],album_name=R.choice([n,name(),None]),duration=R.randint(100,130),explicit=R.choice([True,False,None]),track_number=R.randint(0,120),album_artist=ar[0],year=2020,url='u',song_id='s',list_position=R.randint(1,99),list_length=R.randint(99,2000),list_name=name())
    base=R.choice([n,n,n,name()]); ra=R.choice([ar,[ar[0]],[' & '.join(ar)],[' mit '.join(ar)],R.sample(ar,len(ar)),R.sample(A,2),[]])
    rn=R.choice([base,base+f" (feat. {', '.join(ar[1:])})",f"{', '.join(ar)} - {base}",f"{ar[0]} - {base} [Official Video]",base+" (Live)"])
    r=res.Result(source=R.choice(["YouTube","slider.kz"]) if R.random()<.3 else "YouTube",url=f'u{i}',verified=R.random()<.5,name=rn,duration=s.duration+R.choice([0,0,1,3,8,15]),author=R.choice(A),result_id=str(i),isrc_search=R.random()<.1,artists=tuple(ra),explicit=R.choice([True,False,None]),album=R.choice([s.album_name,name(),None]))
    got=mt.order_results([r],s)
    tpl=R.choice(["{artists} - {title}","{title}","x/{artist}/{track-number} {title}","{list-name}/{list-position} - {title}","plain","{album}/","{year}/...{title}..."])
    lim=R.choice([None,None,40,30]); short=R.random()<.3
    try: fn=fm.create_file_name(s,tpl,"mp3",short=short,file_name_length=lim).as_posix()
    except ValueError: fn=None
    cases.append(dict(song=s.json,result=dict(source=r.source,url=r.url,verified=r.verified,name=r.name,duration=r.duration,author=r.author,result_id=r.result_id,isrc=r.isrc_search,artists=list(r.artists),explicit=r.explicit,album=r.album),score=got.get(r),template=tpl,limit=lim or 255,short=short,file=fn))
json.dump(cases,open('cases.json','w',encoding='utf-8'),ensure_ascii=False)
print(len(cases),'cases; scored',sum(c['score'] is not None for c in cases),'; no file',sum(c['file'] is None for c in cases))
