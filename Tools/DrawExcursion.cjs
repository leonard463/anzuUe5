const fs=require('node:fs'), path=require('node:path');
const {createCanvas,Path2D}=require('@napi-rs/canvas');
const root=path.resolve(__dirname,'..');
const dest=path.join(root,'Content','AnzuData','Media','Guide');
fs.mkdirSync(dest,{recursive:true});
const scale=2;
const base=createCanvas(1280*scale,720*scale), atlas=createCanvas(640*scale,1024*scale);
function context(canvas){const a=canvas.getContext('2d');a.scale(scale,scale);a.lineCap='round';a.lineJoin='round';return a;}
let g=context(base),seed=31735;
const random=()=>{seed=1664525*seed+1013904223>>>0;return seed/4294967296};
const wobble=(r=1)=>(random()*2-1)*r;
const ink='#302322',red='#c83734',graph='#846b69',cream='#fff8eb';
function group(x,y,a,fn,k=1){g.save();g.translate(x,y);g.rotate(a*Math.PI/180);g.scale(k,k);fn();g.restore()}
function shape(d,color,stroke,w=1){
    const p=typeof d==='string'?new Path2D(d):d;
    if(color){g.fillStyle=color;g.fill(p)}
    if(stroke){g.strokeStyle=stroke;g.lineWidth=w;g.stroke(p)}
    return p;
}
function rect(x,y,w,h,c){g.fillStyle=c;g.fillRect(x,y,w,h)}
function circle(x,y,r,c,s,w=1){const p=new Path2D();p.arc(x,y,r,0,Math.PI*2);return shape(p,c,s,w)}
function line(d,c,w,dash=[]){g.setLineDash(dash);const p=shape(d,null,c,w);g.setLineDash([]);return p}
function type(str,x,y,size,c,face='Microsoft YaHei',weight=600,outline=null,sw=1,align='center'){
    g.font=weight+' '+size+'px "'+face+'"';g.textAlign=align;g.textBaseline='middle';
    if(outline){g.lineWidth=sw;g.strokeStyle=outline;g.strokeText(str,x,y)}
    g.fillStyle=c;g.fillText(str,x,y);
}
function spaced(s,x,y,size,c,tracking=2,face='Arial',weight=700){
    g.font=weight+' '+size+'px "'+face+'"';
    let chars=[...s],ws=chars.map(t=>g.measureText(t).width+tracking);
    x-=(ws.reduce((a,b)=>a+b)-tracking)/2;
    chars.forEach((t,i)=>{type(t,x,y,size,c,face,weight,null,0,'left');x+=ws[i]});
}
function shadow(amount,x,y,opacity){g.shadowColor='rgba(42,21,18,'+opacity+')';g.shadowBlur=amount*scale;g.shadowOffsetX=x*scale;g.shadowOffsetY=y*scale}
function clip(p,draw){g.save();g.clip(p);draw();g.restore()}
function clover(x,y,r,c,a=0){
    group(x,y,a,()=>{for(let i=0;i<4;i++){group(0,0,i*90,()=>shape('M0 -.5C-2 -3 -11 -7 -8 -13 Q-6 -18 0 -15 Q6 -18 8 -13 C11 -7 2 -3 0 -.5',c))}},r/16)
}
function rough(coords,jitter=1.1,step=23){
    let d='M'+coords[0].join(' ');
    for(let i=1;i<coords.length;i++){
        let [a,b]=coords[i-1],[x,y]=coords[i],n=Math.ceil(Math.hypot(a-x,b-y)/step);
        for(let j=1;j<n;j++){d+='L'+(a+(x-a)*j/n+wobble(jitter))+' '+(b+(y-b)*j/n+wobble(jitter))}
        d+='L'+x+' '+y;
    }
    return d
}
function torn(x,y,w,h,j=1){
    return rough([[x,y],[x+w,y+1],[x+w-1,y+h],[x,y+h-1],[x,y]],j,5)+'Z';
}
function patch(d,fill,edge,angle=-15,gap=8,s=3){
    const p=shape(d,fill,edge,3.7);
    clip(p,()=>group(628,346,angle,()=>{
        for(let x=-735;x<735;x+=gap+random()*1.2){
            line(rough([[x,-750],[x+wobble(6),753]],1.3,34),edge,s+wobble(.55))
        }
    }));
    return p;
}
function wave(x,y,col='#528591',k=1){
    group(x,y,0,()=>line('M-14 1 q4 0 6 -3 q4 5 8 0 q4 5 8 0 q3 3 6 3',col,1.7),k)
}
function texture(canvas){
    g.save();g.resetTransform();
    let data=g.getImageData(0,0,canvas.width,canvas.height);
    const b=data.data;
    for(let i=0;i<b.length;i+=4){
        if(!b[i+3])continue;
        const t=(wobble(5.4)+wobble(4.3))*.79;
        b[i]+=t;b[i+1]+=t;b[i+2]+=t;
    }
    g.putImageData(data,0,0);g.restore();
}
const geography=JSON.parse(fs.readFileSync(path.join(root,'Art/YamateReference/WalkMap.json'),'utf8'));
const grid={
    East:[[-729,-294],[-419,78],[-380,116],[-310,212],[-290,274],[-240,385],[-172,507],[-110,627],[-90,670],[-59.4,744],[-40,811],[-28,877],[-16.8,965],[-8.15,1049],[0,1114],[8,1168]],
    South:[[-490,95],[-418,121],[-312,139],[-225,158],[-142,181],[-91,212],[-71,231],[-51,252],[-45,262],[-30,283],[-18,306],[0,338],[30,366],[86,397],[126,425],[280,576]],
    Tilt:[[-419,184],[-305,161],[-290,147],[-180,106],[-120,72],[-90,57],[-60,26],[-27,5],[1,-6],[8,-8]],
    West:[[-490,-407],[-418,-311],[-305,-171],[-180,-46],[-130,0],[126,0]]
};
function axis(p,v){
    for(let i=1;i<p.length;i++){
        const [a,b]=p[i-1],[c,d]=p[i];
        if(v<=c)return b+(d-b)*Math.max(0,(v-a)/(c-a));
    }
    return p.at(-1)[1];
}
const layout=([x,y])=>[axis(grid.East,y)+axis(grid.West,x),axis(grid.South,x)+axis(grid.Tilt,y)];
const mapInk=(coords,j=.62,step=19)=>rough(coords.map(layout),j,step);
const table=Object.entries(grid).map(([key,axis])=>'    static constexpr float '+key+'Scale[][2]={'+axis.map(([x,y])=>'{'+x+'f,'+y+'f}').join(',')+'};').join('\n').replace(/([,{])(-?\d+)f/g,'$1$2.f');
fs.writeFileSync(path.join(root,'Source','AnzuUE5','AnzuGuideGrid.inl'),table+'\n');
const pins=[
    ['鹰仓家','house',233,393,174,329, -7086,-30500,-678.7,-90],

    ['石川町邮局','post',412,534,439,514, -1786.25,-29000,-792,94],
    ['学校用地','school',527,178,557,157, -41786.25,-9000,-80,90],
    ['公园前路口','roads',660,324,583,354, -1786.25,-5940,-80,90],
    ['教堂','church',919,149,754,133, -5080,-1680,68.7,180],
    ['传送门','portal',1044,205,1070,183, -4556,-815,63.8,180],
    ['樱花喷泉','fountain',926,316,851,342, 36,-1680,-86.6,0],
    ['展望台','deck',1111,285,1049,313, 440,-140,0,90],
    ['回程门','portal',791,528,766,558, 2875,-435,-3,180],
    ['心形框','heart',904,480,868,424, 2821,0,2.5,0],
    ['爪木崎灯塔','tower',1111,491,1016,531, 15504,0,552.5,0]
].map(([name,icon,x,y,l,t,X,Y,Z,yaw],i)=>({name,icon,x,y,l,t,w:49+name.length*20,X,Y,Z,yaw,i,coast:i>=8}));
const labelPos=[[158,326],[308,468],[386,146],[600,362],[899,186],[1078,217],[824,348],[1043,356]];
for(const q of pins){
    if(q.coast)continue;
    [q.x,q.y]=layout([q.X*.01,q.Y*.01]).map(Math.round);
    [q.l,q.t]=labelPos[q.i];
}
function sheet(){
    group(642,355,-3.2,()=>{
        g.save();shadow(11,1,5,.36);
        shape(torn(-587,-279,1166,553,.86),'#839da2','#746667',1.4);g.restore();
        line('M-580 -269H571V267H-580Z','#f4e5c2',1.3);
    });
    let d='M55 80 L234 77L528 78L873 75L1223 71L1226 274L1224 524L1227 678';
    for(let i=32;i>=0;i--){
        let x=89+i*34.5,y=651+wobble(1.8);
        d+=rough([[x+17,678+wobble(1.7)],[x+3,678+wobble(1.7)],[x+2+wobble(2),y+7]],1,5).replace('M','L');
        d+='C'+[x+14,y+4,x+10,y-10,x,y-10].join(' ')+' C'+[x-11,y-10,x-13,y+4,x-2,y+7].join(' ');
        d+=rough([[x-2,y+7],[x-3+wobble(2),678+wobble(2)],[x-17,677+wobble(1.7)]],.95,5).replace('M','L');
    }
    d+='L58 675L56 394L58 274Z';
    const p=new Path2D(d);
    let paper=g.createLinearGradient(0,64,210,688);
    paper.addColorStop(0,'#f5e2d3');paper.addColorStop(.28,'#fff3e7');paper.addColorStop(.77,'#fbebdb');paper.addColorStop(1,'#ecd8c8');
    g.save();shadow(9,0,4,.37);shape(p,paper,'#b59685',1.5);g.restore();
    clip(p,()=>{
        for(let i=0;i<3500;i++){
            let x=random()*1280,y=random()*720;
            line('M'+x+' '+y+'l'+[10+wobble(9),wobble(3)].join(' '),random()>.5?'#7c484509':'#fffbf51f',.6+wobble(.3))
        }
        streets();
        const crease=g.createLinearGradient(611,0,671,0);
        for(let [at,c] of [[0,'#59453100'],[.46,'#6d463415'],[.5,'#6d463423'],[.51,'#fffdf442'],[1,'#fffdf400']])crease.addColorStop(at,c);
        rect(611,0,61,700,crease);
        inset();
    });
}
function streets(){
    const {coast,roads,trails,homes}=geography;
    const byName=Object.fromEntries(roads.map(([key,w,pts])=>[key,pts]));
    const survey=JSON.parse(fs.readFileSync(path.join(root,'Art/YamateReference/BluffSurvey.json'),'utf8'));
    const outside=new Path2D('M54 97L278 105L297 141L232 169L336 218L426 225L436 298L160 335L65 370Z M55 555L356 534L680 467L732 458L729 604L54 607Z');
    clip(outside,()=>{
        for(const [kind,road] of survey.roads){
            const left=road.map(([x,y])=>layout([x/1.55,y/1.55]));
            if(left.some(([x,y])=>x<741&&x>8&&y>89&&y<646))
                line(rough(left,.47),'#94787354',kind.startsWith('3m')?1.8:3.2);
        }
    });
    const zone=(pts,light,dark,deg=25)=>patch(mapInk(pts)+'Z',light,dark,deg,7.3,3.53);
    const shore=mapInk(coast);
    const [lastX,lastY]=layout(coast.at(-1));
    shape(shore+'L1255 '+(lastY+30)+'L1255 42L560 42Z','#92bbbe','#597e82',3.2);
    g.save();g.translate(8,-6);line(shore,'#f3edcd',1.93);g.restore();
    for(let i=0;i<30;i++)wave(765+random()*439,83+random()*38,'#fffae387',.56+random()*.3);
    for(let i=0;i<9;i++)wave(1192+wobble(13),124+25*i,'#e4f2dd',.7+random()*.3);
    group(1112,109,-4,()=>{shape('M-20 0L19 0L12 7L-14 7Z M-10 -9H9V-2H-10Z M-3 -15H1V-10H-3Z','#425a5b');wave(-5,10,cream,1.4);line('M13 -21q4 -3 8 1q2 -6 8 -5 M-29 -13q3 -3 6 1q1 -5 6 -3','#435558',1.5)});
    // A small printed ferris wheel in the harbour margin.
    group(837,115,-6,()=>{
        line('M-14 23L0 -2L14 23 M-24 23H23','#4f7473',3.38);
        circle(0,-2,23.5,null,'#527879',2.4);
        for(let i=0;i<14;i++){
            group(0,-2,i*360/14,()=>{line('M0 0V-23','#527879',1);circle(0,-23,3,i%2?'#b74c3a':'#fff2d7')});
        }circle(0,-2,4,cream,'#527879',1.66);
    });
    const parkCoast=coast.filter(([x,y])=>x>=-91&&x<=77);
    zone([[-92,-53],...parkCoast,[68,-49],[41,-53],[-37,-54]],'#ccdaaa','#7a915e',21);
    zone([[-91,-365],[-91,-300],[-53,-300],[-53,-365]],'#c5d59d','#678259',17);
    zone([[-451,-84],[-447,-45],[-401,-49],[-397,-82]],'#f1db93','#c6ad5b',32);
    zone([[-159,-230],[-133,-257],[-114,-244],[-123,-203],[-165,-189]],'#d0dbab','#88995c',30);
    zone([[66,-265],[83,-244],[90,-169],[79,-165],[67,-193]],'#d8daa8','#91a366',-30);
    for(const points of homes){
        const [u,v]=layout(points[0]);
        if(v<120||u<66)continue;
        shape(mapInk(points,.44,9)+'Z',random()>.43?'#af887321':'#9172711c','#aa826d44',.65)
    }
    for(const [name,w,coords] of roads){
        const pts=mapInk(coords,.95,23);
        const main=['Bluff','HonDori','Motomachi'].includes(name);
        line(pts,main?'#8a6a62b4':'#96726eb0',main?10.47:w>=4.64?4.4:3.22);
        if(main)line(pts,'#ffecd5',5.94);
    }
    const way=byName.Bluff.slice().reverse();
    const drive=mapInk(way,.24,29);
    line(drive,'#84605dc4',17);line(drive,'#dac557',13.26);line(drive,'#f4e577',8);
    for(const coords of trails)line(mapInk(coords,.31),'#faf1d9',6.1);
    // Home approach, Ishikawa slope, church branch, fountain and belvedere.
    const itinerary=[
        [[-70.86,-305],[-52,-310],[-46,-310],[-46,-290],...way],
        [[-17.86,-59.4],[-17.88,-51],[-21.68,-44],[-21.68,-34],[-20.6,-25.45],[-19.86,-17.0],[-28.94,-13.68],[-35.38,-12.78],[-48.1,-16.8],[-50.8,-16.8]],
        [[-50.8,-16.8],[-42.35,-14.75],[-45.7,-9.71],[-45.56,-8.15]],
        [[-17.86,-59.4],[-18.13,-52.15],[-10,-50.14],[3.09,-49.19],[8.18,-43.56],[9.21,-35.7],[7.48,-28.52],[.36,-23.41],[.36,-16.8],[4.4,-10.32],[4.4,-1.4]],
        byName.HonDori.filter(([x])=>x>=-418&&x<=-17.8)
    ];
    for(const walk of itinerary){
        let route=mapInk(walk,.54,16);
        line(route,'#fff2d499',5.8);line(route,'#cd392f',3.5,[4,7.35]);
    }
    group(243,502,-14,()=>type('石川町',0,0,16,'#766054','STKaiti',700,cream,4));
    group(513,250,-9,()=>type('山手本通',0,0,16,'#766054','STKaiti',700,cream,4));
    group(868,232,-5,()=>type('港见丘公园',0,0,17,'#506542','STKaiti',700,cream,4));
    group(155,181,-14,()=>{
        circle(0,0,32,'#fbefe1b8','#8d655bbd',1.4);
        circle(0,0,27,null,'#987369b8',.7);
        for(let i=0;i<4;i++)group(0,0,90*i,()=>{shape('M-5 0L0 -27V0Z','#75544b');shape('M5 0L0 -27V0Z','#fff7de','#75544b',1)});
        for(let i=0;i<4;i++)group(0,0,90*i+45,()=>shape('M-3 0L0 -14L3 0Z','#977767'));
        circle(0,0,6,cream,'#866350',1);clover(0,0,4,'#9d5e4d',25);
    });
}
function inset(){
    const card=new Path2D(torn(736,398,455,204,1.25));
    g.save();shadow(4,1,3,.35);shape(card,'#fffaf0','#806e62',1);g.restore();
    clip(card,()=>{
        rect(743,405,440,190,'#98bdc0');
        for(let j=0;j<10;j++){
            for(let i=0;i<6;i++){wave(768+76*i+wobble(20),419+18*j+wobble(6),'#fcfff09c',.6+random()*.5)}
        }
        const shore='M736 418 L801 452L867 451Q900 416 954 453L983 459 L1016 448L1066 468L1106 443L1142 461L1156 496L1139 517L1084 524L1053 516 L1028 529L963 523L924 550L871 548L830 573L735 570Z';
        line(shore,'#fdfce1b2',16);shape(shore,'#fbebd5','#887d64',2.5);
        patch('M767 450L811 466L845 467L855 501L825 534L789 542Z','#dbdeac','#799461',24,6,3.2);
        patch('M930 463 L971 474 L1018 462 L1070 491 L1022 507 L966 491Z','#dfdda7','#849260',22,5,2.8);
        const path='M793 530 C838 496 871 518 904 479 C922 483 919 514 975 509L1057 500 Q1077 477 1112 490';
        line(path,'#93796d',9);line(path,'#fff2d3',6);line(path,'#c7332b',3,[3,6]);
        rect(736,398,454,7,'#fffcf4');rect(736,595,455,7,'#fffcf4');rect(736,398,7,204,'#fffcf4');rect(1183,398,8,204,'#fffcf4');
    });
    group(1156,405,10,()=>shape(torn(-44,-10,88,21,2),'#e2cd9ac7'));
    group(804,410,-4,()=>{
        shape(torn(-67,-18,135,37,1.3),'#36484c');
        type('伊豆・爪木崎',0,0,18,cream,'Yu Mincho',800)
    });
    group(1071,433,-8,()=>{line('M-14 0q6 -5 11 2q3 -8 10 -7M-34 4q4 -3 8 1q2 -5 6 -4',ink,1.65)});
}
function heading(){
    let chars=[...'杏铃の巡礼地图'];
    const colors=['#201f22','#fffaf3','#cc3337','#262326','#e1c6bf','#fffcf6','#231f22'];
    const angles=[-5,2,-3,4,-2,2,-3];
    chars.forEach((c,i)=>group(103+i*61,[66,70,64,68,65,70,69][i],angles[i],()=>{
        const cut=torn(-32,-34,65,70,1.65);
        g.save();shadow(1.8,1,3,.3);shape(cut,colors[i],'#372d29',1);g.restore();
        const color=[0,2,3,6].includes(i)?'#fffdfa':i===5?'#bd3032':'#201e20';
        type(c,.5,-1,i===2?49:52,color,i===2?'Yu Mincho':'Noto Serif SC',900,color,i===2?1:1.5)
    }));
    group(1035,34,-1.4,()=>{
        clover(-134,0,11,'#89973c',16);
        spaced("CLOVER DAY'S   /   ANZU EDITION",6,1,12,'#473333',1.17,'Georgia')
    })
}
function icon(id,x,y,c,k=1){
    const p=(d,t=c)=>shape(d,t),s=(d,w=2,t=c)=>line(d,t,w),dot=(a,b,r,t=c)=>circle(a,b,r,t),r=(a,b,w,h,t=c)=>rect(a,b,w,h,t);
    group(x,y,0,()=>{
        switch(id){
        case 'house':
            p('M-23 -3L-10 -15H12L23 -3L18 -3V13H-18V-3Z');p('M-11 -7L1 -22L13 -7');r(9,-20,5,11);r(-4,1,8,12,cream);
            for(let a of [-12,8]){r(a,-2,5,6,cream);s('M'+(a+2.5)+' -2v6',.9)}
            dot(1,-10,2.4,cream);r(-21,13,42,3);break;
        case 'gate':
            for(let a of [-18,13]){r(a,-7,5,23);r(a-1,-9,7,3);dot(a+2.5,-13,3.25)}
            s('M-12 -4Q0 -16 12 -4M-14 12H14M-13 -2H13M0 -10V13',2.4);
            for(let a of [-10,-5,5,10])r(a-1,-7,2,20);
            break;
        case 'garden':
            for(let [a,b,k1] of [[-14,3,.74],[13,2,.67],[0,-5,1]]){
                group(a,b,0,()=>{r(-2,2,4,18);dot(-5,0,7);dot(6,1,7);dot(0,-7,9)},k1)
            }
            s('M-20 15Q-3 13 20 16',3);break;
        case 'post':
            r(-3,6,6,15);p('M-17 -17 Q-16 -20 -11 -20H11Q17 -20 17 -15L15 11H-15Z');
            r(-20,-14,40,3);r(-9,-8,18,2.5,cream);r(-9,-3,18,2.5,cream);r(-1.5,-2,3,9,cream);break;
        case 'school':
            p('M-21 15V-7H-9L0 -17L9 -7H21V15Z');r(-24,14,48,2.5);r(-3,4,6,11,cream);s('M0 -16V-26');p('M1 -26L12 -23L1 -20');
            dot(0,-6,4.5,cream);s('M0 -9V-6L2 -5',1.4);
            for(let a of [-17,-11,8,14])for(let b of [-3,5])r(a,b,3.3,5,cream);
            break;
        case 'roads':
            r(-2,-22,4,39);r(-8,15,16,3);p('M-17 -15H13L21 -10L13 -5H-17Z M14 -1H-12L-20 4L-12 9H14Z');
            s('M-12 -10H10M10 4H-10',1.7,cream);break;
        case 'tree':
            p('M-4 12L-3 1 L-14 -10L-10 -11L-2 -6L1 -17L4 -4L15 -12L4 2L5 12Z');dot(-9,-9,9);dot(0,-15,10);dot(9,-9,9);dot(5,-5,7);
            p('M-15 7L0 11L15 7V17L0 21L-15 17Z');s('M0 12V19',1.75,cream);break;
        case 'church':
            p('M-18 17V-4L-11 -19L-4 -4V1L6 -8L21 3H18V17Z');s('M-11 -27V-16 M-16 -23H-6',2.7);r(-13,-4,4,7,cream);
            p('M2 17V9Q6 0 10 9V17Z',cream);dot(6,0,2,cream);r(-21,16,42,2);break;
        case 'portal':
            s('M-16 16L-16 -4A16 16 0 0 1 16 -4V16M-21 16H21',4.5);
            s('M-10 16V-4A10 10 0 0 1 10 -4V16',1.8);clover(0,2,7,c,18);break;
        case 'fountain':
            p('M-21 6H21Q14 15 3 14V17H11V20H-11V17H-3V14Q-15 15 -21 6 M-11 -7H11Q7 -1 0 -1Q-7 -1 -11 -7');
            s('M0 7V-17M-17 3Q-15 -7 -4 -3M17 3Q15 -7 4 -3M-11 -11Q-8 -20 0 -13Q8 -20 11 -11',2.3);
            dot(0,-21,2.3);dot(-20,-2,1.7);dot(19,-3,1.7);break;
        case 'deck':
            p('M-23 -12L0 -18L23 -12V-8H-23Z');r(-24,7,48,4);for(let a of [-19,-8,8,19])r(a-1.5,-9,3,25);
            s('M-22 -2H22M-22 1H22M-22 16H22');for(let a=-20;a<=20;a+=4)r(a,-3,1,10);break;
        case 'heart':
            s('M0 12C-33 -7 -9 -25 0 -11C9 -25 33 -7 0 12Z',4);r(-2,12,4,6);r(-9,17,18,2.5);break;
        case 'tower':
            p('M-6 -8H6L10 17H-10Z');r(-12,16,24,4);r(-10,-10,20,3);p('M-9 -20L0 -26L9 -20Z');
            s('M-6 -20V-10M6 -20V-10M-24 -20L-12 -17M-24 -12L-12 -15M24 -20L12 -17M24 -12L12 -15',2);
            r(-2,-2,4,4,cream);r(-2,10,4,6,cream);dot(0,-15,2.5);break;
        }
    },k)
}
function cross(x,y,size){
    group(x,y,-5,()=>{
        shape('M-20 -15Q-17 -15 -13 -13L-3 -6L13 -19L19 -18L17 -15L18 -14L4 0L21 16L19 17L21 20L14 18L-2 6Q-11 15 -18 17L-20 12L-7 0L-19 -11Z','#d73528');
        line('M-18 -11L18 18M-16 15L12 -15','#bd3029af',1)
    },size/42)
}
function chip(q,x,y,mode){
    let c=mode?red:ink,w=q.w;
    group(x,y,0,()=>{
        g.save();shadow(1.4,1.6,2,.53);
        shape('M14 4L'+(w-3)+' 3L'+(w-2)+' 32L14 31Z',mode?'#fff2c5':'#fffcf8',c,1.1);g.restore();
        circle(17,16,16.3,c,'#fff9f1',1.6);
        type(String(q.i+1),17,15,20,'#fffbf1','Georgia',700);
        type(q.name,(w-33)/2+30,17.2,19.1,c,'Microsoft YaHei',600);
        if(mode)line('M36 31Q'+(w-31)+' 29 '+(w-2)+' 31',red,2.5)
    });
}
function imprint(){
    group(95,894,-13,()=>{
        circle(0,0,84,null,red,3.4);circle(0,0,78,null,red,1.6);circle(0,0,56,null,red,1.4);
        for(const [t,a] of [['CLOVER  DAYS',-90],['A N Z U',90]]){
            let alt=a===90?-1:1;
            [...t].forEach((s,i)=>group(0,0,a+alt*(i-(t.length-1)/2)*11,()=>{
                group(67,0,90*alt,()=>type(s,0,0,14,red,'Georgia',700))
            }))
        }
        for(const x of [-67,67])clover(x,0,8,red,16);
        clover(0,-14,26,red,18);
        type('巡 礼',0,24,22,red,'Noto Serif SC',900,red,.55);
        g.save();g.globalCompositeOperation='destination-out';
        for(let i=0;i<1260;i++)circle(wobble(87),wobble(87),.6+random()*.7,'#2514087c');
        g.restore()
    })
}
function bottom(){
    rect(58,611,1165,25,'#f2decd9e');
    line('M80 610H1204','#9b786c',1.1,[2,4]);
    cross(103,626,21);type('当前位置',153,626,16.2,ink);
    line('M215 625H260',red,3,[3,6]);type('散步路线',310,626,16.2,ink);
    clover(392,626,9,'#667c35',13);type('选择地点传送',461,626,16.2,ink);
}
function save(name,canvas){fs.writeFileSync(path.join(dest,name+'.png'),canvas.toBuffer('image/png'))}
sheet();heading();bottom();
for(let q of pins)icon(q.icon,q.x,q.y,q.icon==='post'?red:ink);
texture(base);save('Yamate',base);
if(process.argv.includes('--preview')){
    for (const q of pins)chip(q,q.l,q.t,false);
    const preview=createCanvas(1280,720);
    preview.getContext('2d').drawImage(base,0,0,1280,720);
    save('Proof',preview);
}
g=context(atlas);
for(let q of pins){
    const y=q.i*52;
    chip(q,6,y+10,false);chip(q,178,y+10,true);
    icon(q.icon,376,y+26,red,.93);
}
cross(239,853,67);clover(239,956,30,red,15);
circle(506,896,117,'#faf0df');
imprint();
for(let i=0;i<2;i++)group(526,30+i*60,-2,()=>{
    shape(torn(-65,-19,130,38,1.2),i?red:ink);
    line('M-36 -6L-43 0L-36 6 M-41 0H-23',cream,2.3);
    type('返 回',14,0,20,cream,'Microsoft YaHei',600)
});
save('Slips',atlas);
let rows=pins.map(q=>'    {TEXT("'+q.name+'"), '+q.coast+', {'+[q.X,q.Y,q.Z].join(', ')+'}, '+q.yaw+'.f, {'+[q.x,q.y].join(', ')+'}, {'+[q.l,q.t].join(', ')+'}, '+q.w+'.f},');
fs.writeFileSync(path.join(root,'Source','AnzuUE5','AnzuStops.inl'),rows.join('\n')+'\n');
