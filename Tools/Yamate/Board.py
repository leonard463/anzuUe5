"""Write a self-contained drawing from the latest plan, usable under file://."""
from pathlib import Path
import json
from Grade import grade,level

def write_board(root):
    folder=root/'Art/YamateReference'
    drawing=(folder/'WalkMap.json').read_text(encoding='utf-8')
    page=Path(__file__).with_suffix('.html').read_text(encoding='utf-8')
    profile=[]
    for i in range(241):
        y=-285+i/20.
        profile.append((i/20.,round(grade(-17.8625,y),4),round(level(-25.38,y),4)if -284.19<=y<=-275.66 else None))
    page=page.replace('__WALK_MAP__',drawing).replace('__POST_PROFILE__',json.dumps(profile,separators=(',',':')))
    (folder/'streets.html').write_text(page,encoding='utf-8')

if __name__=='__main__':
    write_board(Path(__file__).resolve().parents[2])
