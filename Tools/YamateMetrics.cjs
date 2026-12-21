const fs=require('node:fs')
const path=require('node:path')
const packed=fs.readFileSync(process.argv[2]);
const buf=packed[0]==31?require("zlib").gunzipSync(packed):packed;
function fields(buf,packed=false){
 let idx=0, result={};
 function num(){let a=0,v=0;while(idx<buf.length){let b=buf[idx++];a+=(b&127)*2**v;if(b<128)return a;v+=7}}
 if(packed){let vals=[];while(idx<buf.length)vals.push(num());return vals;}
 while(idx<buf.length){let key=num(),k=key>>3,type=key&7;let val;if(type==0)val=num();else if(type==2){let len=num();val=buf.subarray(idx,idx+len);idx+=len}else if(type==1||type==5){let len=type==1?8:4;val=buf.subarray(idx,idx+len);idx+=len;}else throw Error(type);(result[k]??=[]).push(val)}
 return result;
}
let layers=fields(buf)[3].map(b=>fields(b));
const roads=layers.find(l=>l[1][0].toString()==='RdCL')
const categories=roads[4].map(v=>fields(v)[1]?.[0]?.toString())
const widths={}
for(const road of roads[2]){
    const tags=fields(fields(road)[2][0],true)
    const attributes={}
    for(let i=0;i<tags.length;i+=2)attributes[roads[3][tags[i]].toString()]=categories[tags[i+1]]
    if(attributes.vt_rdctg!=='市区町村道等')continue
    const key=attributes.vt_rnkwidth
    widths[key]=(widths[key]??0)+1
}
console.log({localRoadFeatures:widths})
const layer=layers.find(l=>l[1][0].toString()==='BldA')
const extent=layer[5][0]
const metres=40075016.68558*Math.cos(35.43810485*Math.PI/180)/(65536*extent)
const areaPoints=[]
let valid=0
function polygon(points) {
    if(points.length<3 || points.some(([x,y])=>x<=0||x>=extent||y<=0||y>=extent)) return
    valid++
    let best=Infinity,width=0,depth=0,area=0
    for(let i=0;i<points.length;i++){
        const [x,y]=points[i],[u,v]=points[(i+1)%points.length]
        area+=x*v-y*u
        const theta=Math.atan2(v-y,u-x)
        const a=Math.cos(theta),b=Math.sin(theta)
        const us=points.map(([X,Y])=>X*a+Y*b),vs=points.map(([X,Y])=>Y*a-X*b)
        const A=(Math.max(...us)-Math.min(...us))*metres,B=(Math.max(...vs)-Math.min(...vs))*metres
        if(A*B<best){best=A*B;width=Math.max(A,B);depth=Math.min(A,B)}
    }
    const size=Math.abs(area)*metres*metres/2
    if(size<42 || size>155 || depth<5 || width>15 || size/best<.69)return
    areaPoints.push([width,depth,size])
}
for (const f of layer[2]) {
    const feature=fields(f)
    if (feature[3][0]!==3) continue
    const data=fields(feature[4][0],true)
    let x=0,y=0,ring=[],index=0;
    function number(){ const n=data[index++]; return n%2?-(n+1)/2:n/2; }
    while(index<data.length){
        const op=data[index++]
        for(let i=0;i<(op>>3);i++){
            if((op&7)===7){ polygon(ring);ring=[] }
            else if([1,2].includes(op&7)){x+=number();y+=number();ring.push([x,y])}
            else throw Error('Unrecognised geometry')
        }
    }
}
areaPoints.sort((a,b)=>a[2]-b[2])
const select=(arr,q)=>arr[Math.floor((arr.length-1)*q)]
const summary=areaPoints.map(p=>p[2])
console.log({features:layer[2].length,valid,count:summary.length,quantiles:[.25,.5,.75].map(q=>select(summary,q).toFixed(1)),metres})
const profile=Array.from({length:32},(_,i)=>{
    let [width,depth]=select(areaPoints,(i+.5)/32)
    return '    { '+width.toFixed(2)+', '+depth.toFixed(2)+' }'
})
const output=path.resolve(__dirname,'../Source/AnzuUE5/AnzuLots.inl')
fs.writeFileSync(output,profile.join(',\n')+'\n')
