"use strict";
const savedTheme=localStorage.getItem("ak-portfolio-theme");
if(savedTheme==="dark"||(!savedTheme&&matchMedia("(prefers-color-scheme: dark)").matches)){
  document.documentElement.dataset.theme="dark";
}
document.querySelector("#themeToggle").addEventListener("click",()=>{
  const dark=document.documentElement.dataset.theme!=="dark";
  document.documentElement.dataset.theme=dark?"dark":"light";
  localStorage.setItem("ak-portfolio-theme",dark?"dark":"light");
});
document.querySelector("#copyGithub").addEventListener("click",async()=>{
  const url="https://github.com/BITS-BEYOND-CTRL";
  const status=document.querySelector("#copyStatus");
  try{
    await navigator.clipboard.writeText(url);
    status.textContent="GitHub link copied.";
  }catch{
    status.textContent=url;
  }
});
document.querySelector("#year").textContent=new Date().getFullYear();
if("serviceWorker"in navigator&&location.protocol.startsWith("http")){
  navigator.serviceWorker.register("service-worker.js").catch(()=>{});
}

// Scroll-driven hero centrepiece: abstract portrait form -> radiant strand sphere.
(() => {
  const hero = document.querySelector('.scroll-hero');
  const stage = document.querySelector('.hero-stage');
  const canvas = document.querySelector('#heroCanvas');
  if (!hero || !stage || !canvas) return;
  const ctx = canvas.getContext('2d');
  const copies = [...document.querySelectorAll('.stage-copy')];
  const dots = [...document.querySelectorAll('.stage-dots span')];
  const reduced = matchMedia('(prefers-reduced-motion: reduce)').matches;
  let w = 0, h = 0, dpr = 1, progress = 0, target = 0, raf = 0;
  const points = [];
  const N = 520;
  for (let i = 0; i < N; i++) {
    const t = i / N;
    const a = t * Math.PI * 2;
    // Portrait-ish oval + shoulder mass, deliberately abstract/original.
    const head = i < 390;
    const px = head ? Math.cos(a) * .34 : Math.cos(a) * .58;
    const py = head ? Math.sin(a) * .48 - .08 : .48 + Math.abs(Math.sin(a)) * .22;
    const strand = (i % 130) / 130;
    const sa = (Math.floor(i / 4) / 130) * Math.PI * 2;
    const sr = .12 + strand * .48;
    points.push({px, py, sx: Math.cos(sa) * sr + Math.sin(strand * 9 + sa) * .035, sy: Math.sin(sa) * sr + Math.cos(strand * 7 + sa) * .035, strand, phase: Math.random() * 6.28});
  }
  const mix = (a,b,t)=>a+(b-a)*t;
  const clamp01 = v=>Math.max(0,Math.min(1,v));
  function resize(){
    dpr = Math.min(devicePixelRatio || 1, 2);
    w = stage.clientWidth; h = stage.clientHeight;
    canvas.width = Math.round(w*dpr); canvas.height = Math.round(h*dpr);
    ctx.setTransform(dpr,0,0,dpr,0,0); draw();
  }
  function draw(){
    ctx.clearRect(0,0,w,h);
    const mobile = w < 900;
    const cx = mobile ? w*.5 : w*.60;
    const cy = mobile ? h*.62 : h*.52;
    const scale = Math.min(w,h) * (mobile ? .56 : .66);
    const morph = clamp01((progress-.18)/.64);
    const ease = morph*morph*(3-2*morph);
    const glow = ctx.createRadialGradient(cx,cy,0,cx,cy,scale*.72);
    glow.addColorStop(0,`rgba(249,115,22,${.08+ease*.34})`);
    glow.addColorStop(.35,`rgba(255,190,120,${.05+ease*.16})`);
    glow.addColorStop(1,'rgba(255,255,255,0)');
    ctx.fillStyle=glow; ctx.beginPath(); ctx.arc(cx,cy,scale*.72,0,6.29); ctx.fill();
    // HUD rings / cross markers
    ctx.strokeStyle='rgba(32,33,36,.14)'; ctx.lineWidth=1;
    ctx.beginPath(); ctx.arc(cx,cy,scale*.56,0,6.29); ctx.stroke();
    ctx.beginPath(); ctx.moveTo(cx-scale*.68,cy); ctx.lineTo(cx-scale*.6,cy); ctx.moveTo(cx+scale*.6,cy); ctx.lineTo(cx+scale*.68,cy); ctx.stroke();
    for (const p of points) {
      const breathe = reduced ? 0 : Math.sin(performance.now()/1400 + p.phase)*.006;
      const x = cx + mix(p.px,p.sx,ease)*scale;
      const y = cy + (mix(p.py,p.sy,ease)+breathe)*scale;
      const r = mix(2.4,1.7,p.strand) + ease*(1-p.strand)*2.2;
      const warm = `rgba(${190+Math.round(p.strand*45)},${105+Math.round(p.strand*55)},${78},${.34+p.strand*.3})`;
      const cool = p.strand < .22 ? `rgba(249,${115+Math.round(p.strand*260)},22,.95)` : `rgba(248,250,252,${.48+p.strand*.42})`;
      ctx.fillStyle = ease > .55 ? cool : warm;
      ctx.beginPath(); ctx.arc(x,y,r,0,6.29); ctx.fill();
    }
    // Portrait face light / sphere core
    const core = ctx.createRadialGradient(cx,cy-scale*.08,0,cx,cy-scale*.08,scale*.3);
    core.addColorStop(0,`rgba(255,${Math.round(mix(226,176,ease))},${Math.round(mix(190,64,ease))},${.5+ease*.45})`);
    core.addColorStop(1,'rgba(255,255,255,0)');
    ctx.fillStyle=core; ctx.beginPath(); ctx.arc(cx,cy-scale*.08,scale*.3,0,6.29); ctx.fill();
  }
  function update(){
    const rect = hero.getBoundingClientRect();
    const total = Math.max(1, hero.offsetHeight - innerHeight);
    target = clamp01(-rect.top / total);
    const stageIndex = target < .34 ? 0 : target < .72 ? 1 : 2;
    copies.forEach((el,i)=>el.classList.toggle('active',i===stageIndex));
    dots.forEach((el,i)=>el.classList.toggle('active',i===stageIndex));
    const warm = [244,217,207], cool=[222,232,238];
    const bg = warm.map((v,i)=>Math.round(mix(v,cool[i],target)));
    stage.style.background = `radial-gradient(circle at 58% 48%, rgba(255,255,255,.72), transparent 34%), linear-gradient(135deg, rgb(${bg.join(',')}), rgb(${bg.map(v=>Math.max(0,v-18)).join(',')}))`;
    if (!raf) raf = requestAnimationFrame(tick);
  }
  function tick(){
    raf = 0;
    progress += (target-progress) * (reduced ? 1 : .09);
    draw();
    if (Math.abs(target-progress) > .001) raf = requestAnimationFrame(tick);
  }
  addEventListener('resize',resize,{passive:true});
  addEventListener('scroll',update,{passive:true});
  resize(); update();
})();
