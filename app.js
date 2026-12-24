"use strict";
const $=(s,c=document)=>c.querySelector(s),$$=(s,c=document)=>[...c.querySelectorAll(s)];
$("#year").textContent=new Date().getFullYear();
const reduced=matchMedia("(prefers-reduced-motion: reduce)").matches;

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
    el.innerHTML=`<i style="border-color:transparent transparent ${colour}"></i><b style="background:${colour}">${names[(i+boxIndex*5)%names.length]}</b>`;
    box.appendChild(el);
    let x=Math.random(),y=Math.random(),tx=Math.random(),ty=Math.random(),speed=.0016+Math.random()*.0028;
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
    c.style.borderColor=`transparent transparent ${colour}`;
    c.style.animationDelay=(Math.random()*-3)+"s";
    c.style.transform=`rotate(${Math.random()*50-25}deg) scale(${.72+Math.random()*.75})`;
    cloud.appendChild(c);
  }
}
if("serviceWorker" in navigator&&location.protocol.startsWith("http"))navigator.serviceWorker.register("service-worker.js").catch(()=>{});
