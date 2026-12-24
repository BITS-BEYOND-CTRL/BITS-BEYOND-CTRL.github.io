"use strict";
const $=s=>document.querySelector(s);
const savedTheme=localStorage.getItem("ak-portfolio-theme");
if(savedTheme==="dark"||(!savedTheme&&matchMedia("(prefers-color-scheme: dark)").matches))document.documentElement.dataset.theme="dark";
$("#themeToggle").addEventListener("click",()=>{
 const dark=document.documentElement.dataset.theme!=="dark";
 document.documentElement.dataset.theme=dark?"dark":"light";
 localStorage.setItem("ak-portfolio-theme",dark?"dark":"light");
});
const phrases=["shipping JEE Revision Tracker","building 100 formula flashcards","adding lo-fi focus rooms","learning full-stack development","building in public on GitHub"];
let phraseIndex=0,charIndex=phrases[0].length,deleting=true;
function typeLoop(){
 const phrase=phrases[phraseIndex];
 $("#typingText").textContent=phrase.slice(0,charIndex);
 if(deleting){charIndex--;if(charIndex===0){deleting=false;phraseIndex=(phraseIndex+1)%phrases.length}}
 else{charIndex++;if(charIndex===phrase.length){deleting=true;setTimeout(typeLoop,1700);return}}
 setTimeout(typeLoop,deleting?48:82);
}
if(!matchMedia("(prefers-reduced-motion: reduce)").matches)setTimeout(typeLoop,1600);
function animateCount(el){
 if(el.dataset.done)return;el.dataset.done="1";
 const target=Number(el.dataset.count),start=performance.now(),duration=1300;
 function frame(now){const p=Math.min(1,(now-start)/duration);el.textContent=Math.round(target*(1-Math.pow(1-p,3)));if(p<1)requestAnimationFrame(frame)}
 requestAnimationFrame(frame);
}
document.documentElement.classList.add("js-reveal");
const observer="IntersectionObserver"in window?new IntersectionObserver(entries=>entries.forEach(entry=>{
 if(!entry.isIntersecting)return;
 entry.target.classList.add("revealed");
 entry.target.querySelectorAll("[data-count]").forEach(animateCount);
 if(entry.target.matches("[data-count]"))animateCount(entry.target);
 observer.unobserve(entry.target);
}),{threshold:.01,rootMargin:"0px 0px 12% 0px"}):null;
setTimeout(()=>document.querySelectorAll(".reveal:not(.revealed)").forEach(el=>el.classList.add("revealed")),1400);
document.querySelectorAll(".reveal,[data-count]").forEach(el=>{if(observer)observer.observe(el);else{el.classList.add("revealed");if(el.dataset.count)el.textContent=el.dataset.count}});
$("#copyGithub").addEventListener("click",async()=>{
 const url="https://github.com/BITS-BEYOND-CTRL";
 try{await navigator.clipboard.writeText(url);$("#copyStatus").textContent="GitHub link copied."}
 catch{$("#copyStatus").textContent=url}
});
$("#year").textContent=new Date().getFullYear();
if("serviceWorker"in navigator&&location.protocol.startsWith("http"))navigator.serviceWorker.register("service-worker.js").catch(()=>{});
