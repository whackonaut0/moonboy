import json, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def bright(c): return (54 * c[0] + 183 * c[1] + 19 * c[2]) >> 8
pal = []
for line in open(os.path.join(ROOT, 'data', 'palettes.txt'), encoding='utf-8'):
    t = line.strip()
    if not t or t.startswith('#'): continue
    f = [x.strip() for x in t.split(' | ')]
    hexes = f[4]; keep = hexes.startswith('=')
    rgb = [tuple(int(h[i:i+2], 16) for i in (0, 2, 4)) for h in hexes.lstrip('=').split()]
    if not keep: rgb = sorted(rgb, key=bright)
    pal.append({'name': f[1], 'author': f[2], 'c': ['#%02x%02x%02x' % c for c in rgb]})
PAL_JS = json.dumps(pal, separators=(',', ':'))

html = r'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Moonside Editor — Tileset</title>
<style>
  :root{
    --bg:#11131b; --panel:#181b26; --panel2:#1e2230; --line:#2b3040;
    --ink:#e7eaf4; --dim:#8d94ab; --accent:#7d95de; --good:#86d49a; --warn:#e8c46a; --bad:#e4647a;
  }
  *{box-sizing:border-box}
  body{margin:0;background:var(--bg);color:var(--ink);
       font:14px/1.45 ui-sans-serif,system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
  button,select,input{font:inherit;color:inherit}
  .bar{display:flex;align-items:center;gap:14px;padding:10px 16px;background:var(--panel);
       border-bottom:1px solid var(--line);flex-wrap:wrap}
  .brand{font-weight:700;letter-spacing:.02em}
  .brand small{color:var(--dim);font-weight:400;margin-left:8px}
  .spacer{flex:1}
  .seg{display:flex;border:1px solid var(--line);border-radius:8px;overflow:hidden}
  .seg button{background:var(--panel2);border:0;padding:7px 14px;cursor:pointer;color:var(--dim)}
  .seg button.on{background:var(--accent);color:#11131b;font-weight:600}
  .btn{background:var(--panel2);border:1px solid var(--line);border-radius:8px;padding:7px 14px;cursor:pointer}
  .btn:hover{border-color:var(--accent)}
  .btn.primary{background:var(--accent);color:#11131b;border-color:var(--accent);font-weight:600}
  .meter{display:flex;align-items:center;gap:10px;background:var(--panel2);border:1px solid var(--line);
         border-radius:8px;padding:6px 12px;min-width:260px}
  .meter .num{font-variant-numeric:tabular-nums;font-weight:700;font-size:15px}
  .meter .track{flex:1;height:8px;background:#0d0f16;border-radius:4px;overflow:hidden}
  .meter .fill{height:100%;background:var(--good);transition:width .15s,background .15s}
  .meter .lab{color:var(--dim);font-size:12px;white-space:nowrap}
  main{display:grid;grid-template-columns:1fr 320px;gap:0;height:calc(100vh - 57px)}
  @media (max-width:860px){main{grid-template-columns:1fr;height:auto}}
  .stage{overflow:auto;padding:18px;display:flex;flex-direction:column;align-items:center;gap:14px}
  .side{background:var(--panel);border-left:1px solid var(--line);overflow:auto;padding:16px}
  @media (max-width:860px){.side{border-left:0;border-top:1px solid var(--line)}}
  h3{margin:0 0 10px;font-size:12px;letter-spacing:.09em;text-transform:uppercase;color:var(--dim)}
  .drop{border:2px dashed var(--line);border-radius:14px;padding:46px 30px;text-align:center;color:var(--dim);
        max-width:560px;width:100%}
  .drop.hot{border-color:var(--accent);color:var(--ink)}
  .drop b{color:var(--ink);display:block;margin-bottom:6px;font-size:16px}
  canvas{image-rendering:pixelated;display:block}
  #sheetWrap{position:relative;line-height:0;border:1px solid var(--line);border-radius:6px;overflow:hidden;
             background:
               linear-gradient(45deg,#1a1d28 25%,transparent 25%,transparent 75%,#1a1d28 75%),
               linear-gradient(45deg,#1a1d28 25%,#14171f 25%,#14171f 75%,#1a1d28 75%);
             background-size:16px 16px;background-position:0 0,8px 8px}
  #grid{position:absolute;inset:0;pointer-events:none}
  .row{display:flex;align-items:center;gap:8px;margin-bottom:9px}
  .row label{flex:1;color:var(--dim);font-size:13px}
  select,input[type=number]{background:var(--panel2);border:1px solid var(--line);border-radius:6px;padding:6px 8px}
  select{min-width:132px}
  input[type=number]{width:74px}
  .sub{display:grid;grid-template-columns:repeat(2,1fr);gap:6px;margin:10px 0}
  .sub div{background:var(--panel2);border:1px solid var(--line);border-radius:6px;padding:7px;text-align:center;
           font-size:11px;color:var(--dim)}
  .sub div b{display:block;color:var(--ink);font-size:13px;font-variant-numeric:tabular-nums}
  .note{color:var(--dim);font-size:12.5px;line-height:1.55}
  .warnbox{border:1px solid var(--warn);background:rgba(232,196,106,.08);border-radius:8px;padding:10px 12px;
           font-size:12.5px;margin-bottom:14px}
  .warnbox b{color:var(--warn)}
  .pill{display:inline-block;padding:2px 8px;border-radius:99px;font-size:11px;background:var(--panel2);
        border:1px solid var(--line);color:var(--dim)}
  .swatch{display:flex;gap:3px;margin-top:6px}
  .swatch i{width:100%;height:16px;border-radius:3px;display:block}
  .legend{display:flex;gap:12px;flex-wrap:wrap;font-size:12px;color:var(--dim)}
  .legend span{display:flex;align-items:center;gap:5px}
  .legend i{width:11px;height:11px;border-radius:3px;display:block}
  .hint{color:var(--dim);font-size:12px;text-align:center;max-width:620px}
</style>
</head>
<body>
<div class="bar">
  <div class="brand">Moonside Editor <small>Tileset</small></div>

  <div class="seg" id="scaleSeg">
    <button data-s="8">8 x 8</button>
    <button data-s="16" class="on">16 x 16</button>
  </div>

  <div class="meter" title="The console's sheet holds 256 tiles of 8x8. Identical tiles are stored once.">
    <span class="num" id="mNum">0</span>
    <div class="track"><div class="fill" id="mFill" style="width:0%"></div></div>
    <span class="lab">/ 256 tiles</span>
  </div>

  <label class="row" style="margin:0;gap:6px">
    <span style="color:var(--dim);font-size:13px">Palette</span>
    <select id="palSel"></select>
  </label>

  <div class="spacer"></div>
  <button class="btn" id="loadBtn">Open artwork</button>
  <button class="btn primary" id="expBtn">Copy tileset JSON</button>
  <input type="file" id="file" accept="image/png,image/gif,image/bmp" hidden>
</div>

<main>
  <div class="stage">
    <div class="drop" id="drop">
      <b>Drop your artwork here</b>
      PNG, in the import palette: five greys plus transparency.<br>
      <span class="pill">#000000</span> <span class="pill">#404040</span> <span class="pill">#808080</span>
      <span class="pill">#BFBFBF</span> <span class="pill">#FFFFFF</span> <span class="pill">alpha 0</span>
      <div style="margin-top:14px"><button class="btn" id="loadBtn2">Choose a file</button></div>
    </div>
    <div id="sheetWrap" hidden><canvas id="sheet"></canvas><canvas id="grid"></canvas></div>
    <div class="legend" id="legend" hidden></div>
    <div class="hint" id="hint" hidden></div>
  </div>

  <div class="side">
    <div id="report"></div>
    <h3>Selected tile</h3>
    <div id="selBody" class="note">Nothing selected. Click a tile in the sheet.</div>
  </div>
</main>

<script>
const PALETTES = __PAL__;

// The console's import palette: five guide greys plus transparency. Shade 0 is see-through.
const GREYS = [0x00, 0x40, 0x80, 0xBF, 0xFF];

const TYPES = {
  normal:  {label:'Normal',     colour:'#5a6075', fields:[]},
  block:   {label:'Blocking',   colour:'#e4647a', fields:[]},
  water:   {label:'Water',      colour:'#5aa9e6', fields:[{k:'swim', l:'Swimmable', t:'bool', d:0}]},
  grass:   {label:'Tall grass', colour:'#86d49a', fields:[{k:'rate', l:'Encounter %', t:'num', d:10}]},
  heal:    {label:'Healing',    colour:'#c9a7f0', fields:[{k:'amount', l:'HP per step', t:'num', d:1},
                                                          {k:'every', l:'Every N frames', t:'num', d:30}]},
  hurt:    {label:'Hurting',    colour:'#e8945a', fields:[{k:'amount', l:'Damage per step', t:'num', d:1},
                                                          {k:'every', l:'Every N frames', t:'num', d:30}]},
  ice:     {label:'Ice',        colour:'#9fe8e0', fields:[{k:'slide', l:'Slide tiles', t:'num', d:4}]},
  ledge:   {label:'Ledge',      colour:'#e8c46a', fields:[{k:'dir', l:'Hop direction', t:'dir', d:'down'}]},
};

let img = null;           // the loaded image, as shade indices
let W = 0, H = 0;         // in 8x8 tiles
let scale = 16;           // brush/grid scale: 8 or 16
let zoom = 3;
let sel = null;           // {bx, by} in brush units
let props = {};           // key "bx,by,scale" -> {type, ...fields}
let palIdx = 0;
let report = {total:0, offPalette:0, converted:false};

const $ = id => document.getElementById(id);

// ---- loading -------------------------------------------------------------------------------------------
function readImage(file){
  const fr = new FileReader();
  fr.onload = () => {
    const im = new Image();
    im.onload = () => ingest(im);
    im.src = fr.result;
  };
  fr.readAsDataURL(file);
}

function ingest(im){
  const c = document.createElement('canvas');
  c.width = im.width; c.height = im.height;
  const g = c.getContext('2d', {willReadFrequently:true});
  g.drawImage(im, 0, 0);
  const d = g.getImageData(0, 0, c.width, c.height).data;

  // Snap every pixel to the nearest guide grey, and count the ones that were not already on it. Artwork that
  // is close but not exact still works; artwork that is nowhere near gets told so rather than silently mangled.
  const shades = new Uint8Array(c.width * c.height);
  let off = 0;
  for (let i = 0, p = 0; i < d.length; i += 4, p++){
    if (d[i+3] < 128){ shades[p] = 0; continue; }
    const lum = (d[i]*0.299 + d[i+1]*0.587 + d[i+2]*0.114);
    let best = 0, bd = 1e9;
    for (let s = 0; s < 5; s++){ const dd = Math.abs(lum - GREYS[s]); if (dd < bd){ bd = dd; best = s; } }
    if (bd > 10) off++;
    shades[p] = best + 1;
  }
  img = {w:c.width, h:c.height, s:shades};
  W = Math.floor(c.width / 8); H = Math.floor(c.height / 8);
  report = {total:c.width*c.height, offPalette:off, converted:true,
            ragged:(c.width % 8 || c.height % 8)};
  sel = null; props = {};
  $('drop').hidden = true; $('sheetWrap').hidden = false; $('legend').hidden = false; $('hint').hidden = false;
  zoom = Math.max(2, Math.min(6, Math.floor(620 / Math.max(1, c.width))));
  draw(); drawReport(); drawSel();
}

// ---- the tile budget -----------------------------------------------------------------------------------
// The console stores 256 tiles of 8x8. Identical tiles are one tile, so this counts distinct 8x8 blocks over
// the whole sheet. That is the number that decides whether a tileset can be exported at all.
function tileKey(tx, ty){
  if (!img) return '';
  let k = '';
  for (let y = 0; y < 8; y++){
    const row = (ty*8 + y) * img.w + tx*8;
    for (let x = 0; x < 8; x++) k += img.s[row + x] || 0;
  }
  return k;
}
function distinctTiles(){
  const set = new Set();
  if (!img) return set;
  for (let ty = 0; ty < H; ty++) for (let tx = 0; tx < W; tx++){
    const k = tileKey(tx, ty);
    if (k.indexOf('0') === 0 && /^0+$/.test(k)) continue;        // a wholly empty tile costs nothing: tile 0
    set.add(k);
  }
  return set;
}

// ---- drawing -------------------------------------------------------------------------------------------
function colours(){ return PALETTES[palIdx].c; }

function draw(){
  if (!img) return;
  const cv = $('sheet'), g = cv.getContext('2d');
  cv.width = img.w * zoom; cv.height = img.h * zoom;
  g.imageSmoothingEnabled = false;
  const col = colours();
  const im = g.createImageData(img.w, img.h);
  for (let p = 0; p < img.s.length; p++){
    const s = img.s[p];
    if (!s){ im.data[p*4+3] = 0; continue; }
    const h = col[s-1];
    im.data[p*4]   = parseInt(h.slice(1,3),16);
    im.data[p*4+1] = parseInt(h.slice(3,5),16);
    im.data[p*4+2] = parseInt(h.slice(5,7),16);
    im.data[p*4+3] = 255;
  }
  const tmp = document.createElement('canvas');
  tmp.width = img.w; tmp.height = img.h;
  tmp.getContext('2d').putImageData(im, 0, 0);
  g.clearRect(0,0,cv.width,cv.height);
  g.drawImage(tmp, 0, 0, cv.width, cv.height);
  drawGrid();
}

function drawGrid(){
  const cv = $('grid'), g = cv.getContext('2d');
  cv.width = img.w * zoom; cv.height = img.h * zoom;
  cv.style.width = cv.width + 'px'; cv.style.height = cv.height + 'px';
  $('sheet').style.width = cv.width + 'px'; $('sheet').style.height = cv.height + 'px';
  g.clearRect(0,0,cv.width,cv.height);

  // the 8x8 grid is always there, faintly: it is what the console actually stores
  g.strokeStyle = 'rgba(255,255,255,.07)'; g.lineWidth = 1;
  for (let x = 0; x <= img.w; x += 8){ g.beginPath(); g.moveTo(x*zoom+.5,0); g.lineTo(x*zoom+.5,cv.height); g.stroke(); }
  for (let y = 0; y <= img.h; y += 8){ g.beginPath(); g.moveTo(0,y*zoom+.5); g.lineTo(cv.width,y*zoom+.5); g.stroke(); }

  if (scale === 16){
    g.strokeStyle = 'rgba(255,255,255,.18)';
    for (let x = 0; x <= img.w; x += 16){ g.beginPath(); g.moveTo(x*zoom+.5,0); g.lineTo(x*zoom+.5,cv.height); g.stroke(); }
    for (let y = 0; y <= img.h; y += 16){ g.beginPath(); g.moveTo(0,y*zoom+.5); g.lineTo(cv.width,y*zoom+.5); g.stroke(); }
  }

  // a tab of colour on every tile that has been given a behaviour
  for (const key in props){
    const [bx, by, sc] = key.split(',').map(Number);
    if (sc !== scale) continue;
    const t = TYPES[props[key].type]; if (!t || props[key].type === 'normal') continue;
    g.fillStyle = t.colour;
    g.fillRect(bx*sc*zoom + 2, by*sc*zoom + 2, Math.max(4, 4*zoom/3), Math.max(4, 4*zoom/3));
  }

  if (sel){
    g.strokeStyle = '#7d95de'; g.lineWidth = 2;
    g.strokeRect(sel.bx*scale*zoom+1, sel.by*scale*zoom+1, scale*zoom-2, scale*zoom-2);
  }
}

function drawReport(){
  const set = distinctTiles();
  const n = set.size;
  $('mNum').textContent = n;
  const pct = Math.min(100, n/256*100);
  $('mFill').style.width = pct + '%';
  $('mFill').style.background = n > 256 ? 'var(--bad)' : n > 205 ? 'var(--warn)' : 'var(--good)';

  const r = $('report');
  let html = '';
  if (n > 256){
    html += `<div class="warnbox"><b>${n} distinct tiles — ${n-256} over.</b> The console's sheet holds 256.
             Repeat more blocks, or cut the tileset down, before this can be exported.</div>`;
  }
  if (report.offPalette){
    const pc = (report.offPalette / report.total * 100).toFixed(1);
    html += `<div class="warnbox"><b>${pc}% of pixels were not on the import palette.</b>
             They have been snapped to the nearest of the five greys. If that is a surprise, re-export your art
             using exactly #000000, #404040, #808080, #BFBFBF, #FFFFFF and real transparency.</div>`;
  }
  if (report.ragged){
    html += `<div class="warnbox"><b>The image is not a whole number of 8 px tiles.</b>
             The remainder on the right and bottom edges is ignored.</div>`;
  }
  r.innerHTML = html;

  const legend = $('legend');
  legend.innerHTML = Object.entries(TYPES).filter(([k]) => k !== 'normal')
    .map(([k,t]) => `<span><i style="background:${t.colour}"></i>${t.label}</span>`).join('');

  $('hint').textContent = scale === 16
    ? 'Painting at 16 x 16. The faint grid is the 8 x 8 the console actually stores — four of them to a tile here.'
    : 'Painting at 8 x 8, the console’s own tile size. One cell here is one tile of the sheet.';
}

// ---- the selected tile ---------------------------------------------------------------------------------
function selKey(){ return sel ? `${sel.bx},${sel.by},${scale}` : null; }

function drawSel(){
  const body = $('selBody');
  if (!sel || !img){ body.innerHTML = '<span class="note">Nothing selected. Click a tile in the sheet.</span>'; return; }
  const k = selKey();
  const p = props[k] || (props[k] = {type:'normal'});

  // how many of this tile's 8x8 blocks are shared with the rest of the sheet, and how many are its own
  const n = scale / 8;
  const all = {};
  for (let ty = 0; ty < H; ty++) for (let tx = 0; tx < W; tx++){
    const key = tileKey(tx, ty); all[key] = (all[key] || 0) + 1;
  }
  let shared = 0, unique = 0, blank = 0;
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++){
    const tx = sel.bx*n + x, ty = sel.by*n + y;
    if (tx >= W || ty >= H) continue;
    const key = tileKey(tx, ty);
    if (/^0+$/.test(key)) blank++;
    else if (all[key] > 1) shared++;
    else unique++;
  }

  let html = `<div class="sub">
      <div><b>${unique}</b>its own</div>
      <div><b>${shared}</b>shared</div>
      <div><b>${blank}</b>empty</div>
      <div><b>${sel.bx},${sel.by}</b>position</div>
    </div>`;

  html += `<div class="row"><label for="tType">Behaviour</label>
    <select id="tType">${Object.entries(TYPES).map(([k2,t]) =>
      `<option value="${k2}"${p.type===k2?' selected':''}>${t.label}</option>`).join('')}</select></div>`;

  for (const f of TYPES[p.type].fields){
    if (p[f.k] === undefined) p[f.k] = f.d;
    if (f.t === 'num')
      html += `<div class="row"><label>${f.l}</label><input type="number" data-f="${f.k}" value="${p[f.k]}"></div>`;
    else if (f.t === 'bool')
      html += `<div class="row"><label>${f.l}</label><input type="checkbox" data-f="${f.k}"${p[f.k]?' checked':''}></div>`;
    else if (f.t === 'dir')
      html += `<div class="row"><label>${f.l}</label><select data-f="${f.k}">${
        ['up','down','left','right'].map(d=>`<option${p[f.k]===d?' selected':''}>${d}</option>`).join('')}</select></div>`;
  }

  html += `<h3 style="margin-top:18px">Palette preview</h3>
    <div class="note">${PALETTES[palIdx].name} <span style="opacity:.6">by ${PALETTES[palIdx].author}</span></div>
    <div class="swatch">${colours().map(c=>`<i style="background:${c}"></i>`).join('')}</div>`;

  body.innerHTML = html;

  $('tType').onchange = e => { props[k] = {type:e.target.value}; drawSel(); drawGrid(); };
  body.querySelectorAll('[data-f]').forEach(el => {
    el.onchange = () => {
      props[k][el.dataset.f] = el.type === 'checkbox' ? (el.checked?1:0)
                             : el.type === 'number'   ? Number(el.value) : el.value;
    };
  });
}

// ---- export --------------------------------------------------------------------------------------------
function exportJSON(){
  const set = [...distinctTiles()];
  const index = new Map(set.map((k,i) => [k, i+1]));      // tile 0 is reserved for empty
  const grid = [];
  for (let ty = 0; ty < H; ty++){
    const row = [];
    for (let tx = 0; tx < W; tx++){
      const k = tileKey(tx, ty);
      row.push(/^0+$/.test(k) ? 0 : index.get(k));
    }
    grid.push(row);
  }
  const behaviours = {};
  for (const key in props){
    if (props[key].type === 'normal' && Object.keys(props[key]).length === 1) continue;
    behaviours[key] = props[key];
  }
  return JSON.stringify({
    apollo: 'tileset/1',
    note: 'Tile scale is a brush setting. The console stores 8x8 tiles; 16x16 is four of them.',
    scale, sheet: {w: W, h: H, tilesUsed: set.length, limit: 256},
    tiles: set.map(k => k.split('').map(Number)),         // each is 64 shade values, row by row
    grid, behaviours
  }, null, 1);
}

// ---- wiring --------------------------------------------------------------------------------------------
$('palSel').innerHTML = PALETTES.map((p,i) =>
  `<option value="${i}">${String(i).padStart(2,'0')} ${p.name}</option>`).join('');
$('palSel').onchange = e => { palIdx = +e.target.value; draw(); drawSel(); };

$('scaleSeg').onclick = e => {
  const b = e.target.closest('button'); if (!b) return;
  scale = +b.dataset.s; sel = null;
  [...$('scaleSeg').children].forEach(c => c.classList.toggle('on', c === b));
  drawGrid(); drawReport(); drawSel();
};

$('loadBtn').onclick = $('loadBtn2').onclick = () => $('file').click();
$('file').onchange = e => { if (e.target.files[0]) readImage(e.target.files[0]); };

const drop = $('drop');
['dragenter','dragover'].forEach(ev => document.addEventListener(ev, e => {
  e.preventDefault(); drop.classList.add('hot'); }));
['dragleave','drop'].forEach(ev => document.addEventListener(ev, e => {
  e.preventDefault(); drop.classList.remove('hot'); }));
document.addEventListener('drop', e => {
  const f = e.dataTransfer.files[0]; if (f) readImage(f);
});

$('grid').addEventListener('click', e => {
  const r = e.currentTarget.getBoundingClientRect();
  const px = (e.clientX - r.left) / zoom, py = (e.clientY - r.top) / zoom;
  sel = {bx: Math.floor(px/scale), by: Math.floor(py/scale)};
  drawGrid(); drawSel();
});

$('expBtn').onclick = async () => {
  if (!img) return;
  const txt = exportJSON();
  try{
    await navigator.clipboard.writeText(txt);
    $('expBtn').textContent = 'Copied';
    setTimeout(() => $('expBtn').textContent = 'Copy tileset JSON', 1400);
  }catch(err){
    const w = $('selBody');
    w.innerHTML = '<h3>Tileset JSON</h3><textarea style="width:100%;height:300px;background:var(--panel2);'
      + 'border:1px solid var(--line);border-radius:6px;padding:8px;color:var(--ink)"></textarea>';
    w.querySelector('textarea').value = txt;
    w.querySelector('textarea').select();
  }
};
</script>
</body>
</html>
'''
open('index.html', 'w', encoding='utf-8', newline='\n').write(html.replace('__PAL__', PAL_JS))
print('index.html', len(open('index.html').read()), 'bytes')
