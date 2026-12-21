"""Extract the selected Anri voice lines. Only the project WAVs are written."""
from pathlib import Path
import sys
import shutil
import wave
import numpy as np

source=Path(__file__).resolve().parents[2]/'voice_train'/'anri'
target=Path(__file__).resolve().parents[1]/'Art'/'Sound'
target.mkdir(parents=True,exist_ok=True)
events={
    'aim': ('0021528', 'よし！', 0, 1.17),
    'fire': ('0025188', '『はいっ！』', 0, None),
    'pray': ('0025195', 'お願いします', 0, None),
    'bunnyStart': ('0021382', '『おー！』', 0, None),
    'wave': ('0020172', 'どうも', 0, None),
    'photoStart': ('0021092', '記念撮影してくれるみたいですよ', 2.78, None),
    'lineUp': ('0021093', 'ささ、早く並んでください', 0, 2.58),
    'photo': ('0021094', '笑って……', 2.13, 3.2),
    'double': ('0020593', 'やっふー♪　でもありません！', 0, None),
    'push': ('0025063', 'ファイト－！', 0.99, 1.98),
    'rail': ('0023121', 'お兄ちゃんとずっと一緒にいたいですもん', 1.43, None),
    'uniform': ('0022836', 'いかがですか？', 1.84, 4.12),
    'office': ('0020626', 'さて、どうでしょう', 0, None),
    'toast': ('0023127', '乾杯！', 0, None),
}
# The drive letter in the transcript belongs to the recording workstation.
lines={}
with (source.parent/'anri_process.list').open('r',encoding='utf-8-sig') as index:
    for line in index:
        fields=line.strip().split('|',3)
        if len(fields)==4 and fields[1:3]==['anri','JA']:
            lines[Path(fields[0]).stem]=fields[3].strip()

# Offsets fall in the original pauses between phrases.
for event in sys.argv[1:] or events:
    stem,text,start,end=events[event]
    if text not in lines.get(stem,''):
        raise ValueError((stem,lines.get(stem)))
    if event in ('double','toast'):
        original=source/(stem+'.wav')
        shutil.copyfile(original,target/('anri_'+event+'.wav'))
        with wave.open(str(original),'rb') as src:
            print(event,stem,src.getnframes()/src.getframerate())
        continue
    with wave.open(str(source/(stem+'.wav')),'rb') as src:
        if src.getsampwidth()!=2:
            raise ValueError(stem)
        rate=src.getframerate()
        a=np.frombuffer(src.readframes(src.getnframes()),'<i2').reshape(-1,src.getnchannels()).mean(1)/32768.
    a=a[round(start*rate):round(end*rate) if end is not None else None]
    # Keep consonants and breath tails. Trim the recording pad for immediate reactions.
    active=np.flatnonzero(np.abs(a)>max(.0007,.006*np.abs(a).max()))
    a=a[max(0,active[0]-rate//20):active[-1]+rate//8].copy()
    n=min(rate//140,len(a)//2)
    a[:n]*=np.linspace(0,1,n)
    a[-n:]*=np.linspace(1,0,n)
    a*=min(.86/np.abs(a).max(),.115/np.sqrt(np.mean(a*a)))
    with wave.open(str(target/('anri_'+event+'.wav')),'wb') as dst:
        dst.setparams((1,2,rate,0,'NONE','not compressed'))
        dst.writeframes(np.rint(32767*a).astype('<i2').tobytes())
    print(event,stem,round(len(a)/rate,2))
