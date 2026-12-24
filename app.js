"use strict";
const $=(s,c=document)=>c.querySelector(s),$$=(s,c=document)=>[...c.querySelectorAll(s)];
$("#year").textContent=new Date().getFullYear();
const reduced=false; // Ak explicitly requested full motion on every device

// Reveal on scroll
const io=new IntersectionObserver(es=>es.forEach(e=>{if(e.isIntersecting){e.target.classList.add("visible");io.unobserve(e.target)}}),{threshold:.14});
$$(".reveal").forEach(el=>io.observe(el));

// Scroll progress + active nav
const sections=["top","work","about","contact"];
function onScroll(){
  const max=document.documentElement.scrollHeight-innerHeight;
  $("#progressBar").style.height=(max>0?scrollY/max*100:0)+"%";
  let current="top";
  for(const id of sections){const el=document.getElementById(id);if(el&&el.getBoundingClientRect().top<innerHeight*.45)current=id}
  $$(".pill-nav a").forEach(a=>a.classList.toggle("active",a.getAttribute("href")==="#"+current));
}
addEventListener("scroll",onScroll,{passive:true});onScroll();

// Copy phone
$("#copyPhone").addEventListener("click",async()=>{
  const btn=$("#copyPhone"),status=$("#copyStatus");
  try{await navigator.clipboard.writeText("+919799211121");btn.textContent="Copied ✓";status.textContent="Number copied — call or WhatsApp anytime."}
  catch{btn.textContent="+91 97992 11121";status.textContent="Tap the number to call."}
  setTimeout(()=>btn.textContent="Copy number",2200);
});

// Roaming named cursors — the live-canvas signature
const names=["Nilesh","Design","Code","Build","Ship","Ak","Create","Freelance","JEE","Mobile","Web","Bold","Focus","Launch"];
const colours=["#38bdf8","#a3e635","#f472b6","#facc15","#fb923c","#a78bfa","#22d3ee","#f87171"];
$$("[data-swarm]").forEach((box,boxIndex)=>{
  const count=reduced?0:Math.min(+box.dataset.swarm,innerWidth<680?7:14);
  for(let i=0;i<count;i++){
    const el=document.createElement("span");el.className="roam-cursor";
    const colour=colours[(i+boxIndex*3)%colours.length];
    el.innerHTML=`<i style="background:${colour}"></i><b style="background:${colour}">${names[(i+boxIndex*5)%names.length]}</b>`;
    box.appendChild(el);
    let x=Math.random(),y=Math.random(),tx=Math.random(),ty=Math.random(),speed=.004+Math.random()*.005;
    (function move(){
      x+=(tx-x)*speed*8;y+=(ty-y)*speed*8;
      if(Math.abs(tx-x)<.02&&Math.random()<.012){tx=Math.random();ty=Math.random()}
      el.style.transform=`translate(${x*box.clientWidth}px,${y*box.clientHeight}px)`;
      requestAnimationFrame(move);
    })();
  }
});

// Contact cursor cloud
const cloud=$("#cursorCloud");
if(cloud){
  const total=innerWidth<680?46:86;
  for(let i=0;i<total;i++){
    const c=document.createElement("i");c.className="cloud-cursor";
    const colour=colours[i%colours.length];
    const angle=Math.random()*Math.PI*2,radius=Math.pow(Math.random(),.62);
    const x=50+Math.cos(angle)*radius*42,y=46+Math.sin(angle)*radius*38;
    c.style.left=x+"%";c.style.top=y+"%";c.style.color=colour;
    c.style.background=colour;
    c.style.animationDelay=(Math.random()*-3)+"s";
    c.style.transform=`rotate(${Math.random()*50-25}deg) scale(${.72+Math.random()*.75})`;
    cloud.appendChild(c);
  }
}
if("serviceWorker" in navigator&&location.protocol.startsWith("http"))navigator.serviceWorker.register("service-worker.js").catch(()=>{});

// v4.1 motion: split giant word into staggered letters
const giant=$(".giant");
if(giant&&!reduced){
  const word=giant.textContent.trim();giant.textContent="";
  [...word].forEach((ch,i)=>{const s=document.createElement("span");s.className="letter";s.style.setProperty("--i",i);s.textContent=ch;giant.appendChild(s)});
}
// Count-up stats when hero settles
$$(".stats strong").forEach(el=>{
  const target=parseInt(el.textContent,10);if(reduced||!target)return;
  const start=performance.now()+750,dur=1100;
  (function tick(now){const p=Math.min(1,Math.max(0,(now-start)/dur));const e=1-Math.pow(1-p,3);
    el.textContent=String(Math.round(target*e)).padStart(2,"0");if(p<1)requestAnimationFrame(tick)})(performance.now());
});
// Portrait + hero parallax on pointer devices
const hero=$(".hero"),portraitWrap=$(".portrait-wrap");
if(hero&&portraitWrap&&matchMedia("(pointer:fine)").matches&&!reduced){
  hero.addEventListener("pointermove",e=>{
    const x=e.clientX/innerWidth-.5,y=e.clientY/innerHeight-.5;
    portraitWrap.style.transform=`translateX(calc(-38% + ${x*18}px)) translateY(${y*10}px)`;
    if(giant)giant.style.translate=`${x*-14}px ${y*-6}px`;
  });
  hero.addEventListener("pointerleave",()=>{portraitWrap.style.transform="";if(giant)giant.style.translate=""});
}
// Magnetic primary buttons
if(matchMedia("(pointer:fine)").matches&&!reduced){
  $$(".btn-red,.hire,.circle-link").forEach(el=>{
    el.addEventListener("pointermove",e=>{const r=el.getBoundingClientRect();
      el.style.transform=`translate(${(e.clientX-r.left-r.width/2)*.16}px,${(e.clientY-r.top-r.height/2)*.22}px) scale(1.04)`});
    el.addEventListener("pointerleave",()=>el.style.transform="");
  });
}
// Cursor selection pulses: one roaming cursor periodically "selects"
if(!reduced)setInterval(()=>{
  const cursors=$$(".roam-cursor");if(!cursors.length)return;
  const pick=cursors[Math.floor(Math.random()*cursors.length)];
  pick.classList.add("selecting");setTimeout(()=>pick.classList.remove("selecting"),900);
},1600);
// Contact cloud scatter near pointer
const cloudWrap=$(".cursor-cloud-wrap");
if(cloudWrap&&matchMedia("(pointer:fine)").matches&&!reduced){
  cloudWrap.addEventListener("pointermove",e=>{
    const r=cloudWrap.getBoundingClientRect(),mx=e.clientX-r.left,my=e.clientY-r.top;
    $$(".cloud-cursor",cloudWrap).forEach(c=>{
      const dx=c.offsetLeft-mx,dy=c.offsetTop-my,d=Math.hypot(dx,dy);
      c.style.translate=d<130?`${dx/d*26}px ${dy/d*26}px`:"0 0";
    });
  });
  cloudWrap.addEventListener("pointerleave",()=>$$(".cloud-cursor",cloudWrap).forEach(c=>c.style.translate="0 0"));
}

// v6 intro cursor explosion / convergence
const introBox=$(".intro-cursors");
if(introBox){
  const cols=["#facc15","#f472b6","#38bdf8","#a3e635","#fb923c","#a78bfa","#22d3ee","#f87171"];
  for(let i=0;i<64;i++){
    const c=document.createElement("i");c.className="intro-cursor";
    const a=Math.random()*Math.PI*2,dist=24+Math.random()*38,orbit=15+Math.random()*17;
    c.style.background=cols[i%cols.length];c.style.color=cols[i%cols.length];
    c.style.setProperty("--x",Math.cos(a)*dist+"vmin");c.style.setProperty("--y",Math.sin(a)*dist*.72+"vmin");
    c.style.setProperty("--ox",Math.cos(a)*orbit+"vmin");c.style.setProperty("--oy",Math.sin(a)*orbit*.62+"vmin");
    c.style.setProperty("--r",(Math.random()*360)+"deg");c.style.setProperty("--d",(Math.random()*.35)+"s");
    introBox.appendChild(c);
  }
  setTimeout(()=>$("#intro")?.remove(),4100);
}
// Dimension labels + action cursor wording from reference
$$(".currently,.stats .card,.about-card").forEach((el,i)=>el.dataset.size=`${Math.round(el.clientWidth)} × ${Math.round(el.clientHeight)}`);
const actions=["laying out","filling in","wireframing","adding content","styling","reviewing","placing","building"];
$$(".roam-cursor b").forEach((b,i)=>{b.textContent=actions[i%actions.length]});

// v7 build-on-scroll: arrows -> box -> typing -> fill, for every block
(function(){
  const cols=["#facc15","#f472b6","#38bdf8","#a3e635","#fb923c","#a78bfa","#22d3ee"];
  const items=$$(".section-head,.project,.about-card,.skill-strip,.contact-copy,.contact-bar,.social-strip,.currently,.stats .card,.hero-left,.hero-right");
  const typeEls=$$(".section-head h2,.section-head p,.project h3,.project-desc p,.about-card h3,.about-card p,.contact-title,.contact-copy p,.currently h3,.currently p,.intro,.role");
  const originals=new Map();
  typeEls.forEach(el=>{originals.set(el,el.innerHTML);el.dataset.plain=el.textContent.replace(/\s+/g," ").trim()});
  function typeIn(el){
    const plain=el.dataset.plain;if(!plain)return Promise.resolve();
    el.classList.add("typing");el.textContent="";
    const speed=el.matches("h2,h3,.contact-title")?34:13;let i=0;
    return new Promise(done=>{
      (function step(){el.textContent=plain.slice(0,++i);
        if(i<plain.length)setTimeout(step,speed);else{el.innerHTML=originals.get(el);el.classList.remove("typing");done()}})();
    });
  }
  function flyCursors(el){
    const r=el.getBoundingClientRect();
    const corners=[[r.left,r.top],[r.right-17,r.top],[r.left,r.bottom-24],[r.right-17,r.bottom-24]];
    corners.forEach(([x,y],i)=>{
      const c=document.createElement("i");c.className="build-cursor";
      c.style.background=cols[(i+Math.floor(Math.random()*7))%cols.length];c.style.color=c.style.background;
      c.style.left=(innerWidth/2+(Math.random()-.5)*innerWidth*.8)+"px";
      c.style.top=(innerHeight*.85+Math.random()*80)+"px";
      document.body.appendChild(c);
      requestAnimationFrame(()=>{c.style.left=x+"px";c.style.top=y+"px"});
      setTimeout(()=>{c.style.opacity="0";setTimeout(()=>c.remove(),500)},1750+i*160);
    });
    const dim=document.createElement("span");dim.className="build-dim";
    dim.textContent=`${Math.round(r.width)} × ${Math.round(r.height)}`;el.appendChild(dim);
    setTimeout(()=>dim.remove(),2600);
  }
  async function build(el){
    if(el.dataset.built)return;el.dataset.built="1";
    el.classList.add("building");flyCursors(el);
    await new Promise(r=>setTimeout(r,1050));
    const inside=typeEls.filter(t=>el.contains(t));
    for(const t of inside)await typeIn(t);
    el.classList.remove("building");el.classList.add("built");
  }
  items.forEach(el=>el.classList.add("build-item"));
  const bio=new IntersectionObserver(es=>{
    es.forEach((e,i)=>{if(e.isIntersecting){bio.unobserve(e.target);setTimeout(()=>build(e.target),i*260)}});
  },{threshold:.22,rootMargin:"0px 0px -8% 0px"});
  // Hero builds right after intro; everything else as it scrolls into view
  setTimeout(()=>items.forEach(el=>bio.observe(el)),3300);
})();
