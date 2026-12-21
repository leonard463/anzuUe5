const fs = require('node:fs')
const path = require('node:path')
const zlib = require('node:zlib')

function elevationData(file) {
    const b = fs.readFileSync(file)
    if (b.readUInt32BE(16)!==256 || b.readUInt32BE(20)!==256 || b[24]!==8 || b[25]!==2 || b[28]!==0)
        throw Error('Expected 256x256 GSI RGB24 DEM')
    const blocks = []
    for (let i=8; i<b.length; ) {
        const n=b.readUInt32BE(i)
        if(b.toString('ascii',i+4,i+8)==='IDAT') blocks.push(b.subarray(i+8,i+8+n))
        i+=n+12
    }
    const scan=zlib.inflateSync(Buffer.concat(blocks))
    const pixels=Buffer.alloc(256*768)
    const paeth=(a,b,c)=>{
        const p=a+b-c, da=Math.abs(p-a), db=Math.abs(p-b), dc=Math.abs(p-c)
        return da<=db && da<=dc ? a : db<=dc ? b : c
    }
    for(let y=0;y<256;y++){
        const filter=scan[y*769]
        for(let x=0;x<768;x++){
            const k=y*768+x
            const a=x<3?0:pixels[k-3],u=y?pixels[k-768]:0,c=x<3||!y?0:pixels[k-771]
            pixels[k]=scan[y*769+1+x]+[0,a,u,(a+u)>>1,paeth(a,u,c)][filter]
        }
    }
    return (x,y)=>{
        const code=pixels.readIntBE((256*y+x)*3,3)
        return code===-8388608 ? 0 : code*.01
    }
}

const dem=elevationData(process.argv[2])
const lat=35.4406*Math.PI/180, lon=139.6539
const ox=((lon+180)/360*8192-7273)*256-.5
const oy=((1-Math.asinh(Math.tan(lat))/Math.PI)/2*8192-3232)*256-.5
const resolution=40075016.68558*Math.cos(lat)/2097152
const lerp=(a,b,t)=>a+(b-a)*t
function sample(east,north) {
    const x=ox+east/resolution,y=oy-north/resolution
    const i=Math.floor(x),j=Math.floor(y)
    if(i<0||i>254||j<0||j>254)throw Error('Sample outside tile')
    return lerp(lerp(dem(i,j),dem(i+1,j),x-i),lerp(dem(i,j+1),dem(i+1,j+1),x-i),y-j)
}
const rows=Array.from({length:85},(_,j)=>Array.from({length:55},(_,i)=>{
    const e=(i-50)*25,n=(j-56)*25
    const h=(4*sample(e,n)+sample(e-14,n)+sample(e+14,n)+sample(e,n-14)+sample(e,n+14))/8
    return Math.round(h*10)
}))
const grid=rows.map(row=>'    { '+row.join(', ')+' }').join(',\n')+'\n'
fs.writeFileSync(path.resolve(__dirname,'../Source/AnzuUE5/AnzuRelief.inl'),grid)
console.log({samples:rows.flat().length,originHeight:rows[56][50]*.1,
             min:Math.min(...rows.flat())*.1,max:Math.max(...rows.flat())*.1,metresPerPixel:resolution})
