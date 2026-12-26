// 从同一份矢量路径生成菜单栏以外使用的应用图标和 Windows 多分辨率图标。
'use strict';
const {createCanvas, Path2D} = require('@napi-rs/canvas');
const fs = require('node:fs');
const path = require('node:path');
const assets = path.join(__dirname, '../../Assets');

function icon(size) {
    const canvas = createCanvas(size, size);
    const g = canvas.getContext('2d');
    g.scale(size / 256, size / 256);
    const ink = '#222136';
    const fill = (d, color, border, width) => {
        const shape = new Path2D(d);
        if (border) {
            g.lineJoin = 'round';
            g.strokeStyle = border;
            g.lineWidth = width;
            g.stroke(shape);
        }
        g.fillStyle = color;
        g.fill(shape);
    };
    const oval = (x,y,rx,ry,color) => {
        g.beginPath();
        g.ellipse(x,y,rx,ry,0,0,2*Math.PI);
        g.fillStyle = color;
        g.fill();
    };
    const gold = g.createLinearGradient(40,8,185,248);
    gold.addColorStop(0,'#FFE48B');
    gold.addColorStop(.55,'#FFBF53');
    gold.addColorStop(1,'#FF9951');
    fill('M128 5 C225 5 251 9 251 128 C251 232 243 251 128 251 C22 251 5 242 5 128 C5 18 17 5 128 5Z',gold);
    g.save();
    g.translate(115,127);
    g.rotate(-.105);
    g.translate(-115,-127);
    const head = 'M35 132 C34 116 39 105 44 96 L44 53 Q44 36 58 44 L96 67 Q120 62 140 68 L177 46 Q190 37 191 54 L192 100 C205 124 207 158 185 177 C157 204 78 203 50 176 Q34 161 35 132Z';
    fill(head, ink);
    if (size >= 32) {
        fill('M55 88 L55 60 Q56 56 60 59 L82 74 Q68 78 55 88Z', '#FF926C');
        fill('M155 75 L176 60 Q181 57 181 63 L181 90 Q170 80 155 75Z', '#FF926C');
    }
    for (const x of [86,150]) {
        oval(x,126,20,23,'#FFDC75');
        if (size >= 24) {
            oval(x+5,130,9,15,ink);
            if (size >= 48) oval(x+1,121,3.5,4,'#FFFFF2');
        }
    }
    if (size >= 32) {
        fill('M112 147 Q118 144 124 147 Q127 151 118 156 Q109 151 112 147Z', '#FFAB93');
        const smile = new Path2D('M106 158 Q111 165 118 157 Q125 165 130 158');
        g.lineWidth = 3.5;
        g.strokeStyle = '#FFE6C5';
        g.lineCap = 'round';
        g.stroke(smile);
    }
    g.restore();
    fill('M154 149 L224 187 L193 194 L207 221 L190 229 L176 201 L156 222Z', '#FFFDF4', ink, size < 32 ? 14 : 10);
    return canvas.toBuffer('image/png');
}

fs.mkdirSync(assets, {recursive:true});
fs.writeFileSync(path.join(assets, 'AppIcon.png'),icon(1024));
const sizes = [16,20,24,32,40,48,64,128,256];
const frames = sizes.map(icon);
const header = Buffer.alloc(6 + 16 * sizes.length);
header.writeUInt16LE(1,2);
header.writeUInt16LE(sizes.length,4);
let offset = header.length;
frames.forEach((png,i) => {
    const base = 6 + 16*i;
    header[base] = header[base+1] = sizes[i] % 256;
    header.writeUInt16LE(1, base+4);
    header.writeUInt16LE(32, base+6);
    header.writeUInt32LE(png.length, base+8);
    header.writeUInt32LE(offset, base+12);
    offset += png.length;
});
fs.writeFileSync(path.join(assets, 'AppIcon.ico'), Buffer.concat([header,...frames]));
