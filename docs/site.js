// Language picker and light/dark switch for every page of the website.
// Texts that change per page come from the JSON block with id "i18n" in the page.
// The front page has one file per language (index.html, index.no.html, ...; tools/site/build_front.py) and no
// language texts here: then only the theme switch is set up.
(function(){
var J=document.getElementById("i18n");
var M=J?JSON.parse(J.textContent):null,L=["en","no","de","pl","nl","ja"];
function ok(c){return L.indexOf(c)>=0;}
function pick(){
  var h=location.hash.slice(1);if(ok(h))return h;
  try{var s=localStorage.getItem("pinglymotion-lang");if(ok(s))return s;}catch(e){}
  var n=navigator.languages&&navigator.languages.length?navigator.languages:[navigator.language||""];
  for(var i=0;i<n.length;i++){var c=String(n[i]).toLowerCase().split("-")[0];if(c==="nb"||c==="nn")c="no";if(ok(c))return c;}
  return "en";
}
function show(c,store){
  var m=M[c],a=document.getElementsByTagName("article");
  for(var i=0;i<a.length;i++){a[i].className=a[i].id===c?"on":"";}
  document.documentElement.lang=m.lang;document.title=m.title;
  var d=document.querySelector('meta[name="description"]');if(d)d.setAttribute("content",m.desc);
  var k=document.querySelectorAll(".langs a");
  for(var j=0;j<k.length;j++){if(k[j].getAttribute("href")==="#"+c)k[j].setAttribute("aria-current","true");else k[j].removeAttribute("aria-current");}
  var s=document.querySelector(".skip");s.textContent=m.skip;s.setAttribute("href","#"+c);s.setAttribute("lang",m.lang);
  document.getElementById("theme-label").textContent=m.theme;
  var b=document.querySelectorAll("[data-theme-choice]");
  for(var t=0;t<b.length;t++){b[t].textContent=m[b[t].getAttribute("data-theme-choice")];}
  if(store){try{localStorage.setItem("pinglymotion-lang",c);}catch(e){}}
}
var dark=window.matchMedia?window.matchMedia("(prefers-color-scheme: dark)"):null;
function theme(){var t=document.documentElement.getAttribute("data-theme");return t||(dark&&dark.matches?"dark":"light");}
function marks(){var t=theme(),b=document.querySelectorAll("[data-theme-choice]");
  for(var i=0;i<b.length;i++){b[i].setAttribute("aria-pressed",b[i].getAttribute("data-theme-choice")===t?"true":"false");}}
function setTheme(t){document.documentElement.setAttribute("data-theme",t);try{localStorage.setItem("pinglymotion-theme",t);}catch(e){}marks();}
var tb=document.querySelectorAll("[data-theme-choice]");
for(var q=0;q<tb.length;q++){tb[q].addEventListener("click",function(){setTheme(this.getAttribute("data-theme-choice"));});}
if(dark){var f=function(){marks();};if(dark.addEventListener)dark.addEventListener("change",f);else if(dark.addListener)dark.addListener(f);}
marks();
if(!M)return;
var c=pick();show(c,false);
if(location.hash){window.addEventListener("load",function(){setTimeout(function(){window.scrollTo(0,0);},0);});}
if(location.hash.slice(1)!==c&&history.replaceState){try{history.replaceState(null,"","#"+c);}catch(e){}}
window.addEventListener("hashchange",function(){var h=location.hash.slice(1);if(ok(h)){show(h,true);window.scrollTo(0,0);}});
})();
// The small moving stick figures of the full-screen scenes on the front page (canvas[data-fig], design 13). They are
// pictures only (the scene's text says everything). One button pauses and plays all of them; when the system asks for
// less motion they start standing still; a figure that is out of sight is not drawn. Nothing is fetched.
(function(){
var cs=document.querySelectorAll("canvas[data-fig]");if(!cs.length||!cs[0].getContext)return;
var btn=document.getElementById("scene-toggle"),box=document.getElementById("journey");
var mq=window.matchMedia?window.matchMedia("(prefers-reduced-motion: reduce)"):null;
var playing=!(mq&&mq.matches),clock=0,last=null,raf=0,figs=[];
function Fig(c){
  var o={color:"#ffffff",width:6,glow:0,motion:"dance",head:"fill",speed:1};
  try{var d=JSON.parse(c.getAttribute("data-fig"));for(var k in d)if(Object.prototype.hasOwnProperty.call(d,k))o[k]=d[k];}catch(e){}
  this.c=c;this.o=o;this.seen=true;this.n=0;
}
function P(x,y){return {x:x,y:y};}
function seg(a,len,ang){return P(a.x+Math.sin(ang)*len,a.y+Math.cos(ang)*len);}
Fig.prototype.draw=function(){
  var c=this.c,o=this.o,r=c.getBoundingClientRect(),dpr=window.devicePixelRatio||1;
  var w=Math.max(1,Math.round(r.width*dpr)),h=Math.max(1,Math.round(r.height*dpr));
  if(c.width!==w||c.height!==h){c.width=w;c.height=h;}
  var x=c.getContext("2d"),t=0.6+clock*o.speed,s=Math.min(w/2.2,h/10.5),m=o.motion;
  var bob=0,lean=0,aL1=0.25,aL2=0.2,aR1=-0.25,aR2=-0.2,lL1=0.12,lL2=0,lR1=-0.12,lR2=0,jump=0,k;
  if(m==="dance"){k=Math.sin(t*4);bob=Math.abs(k)*0.35;lean=k*0.12;aL1=2.4+k*0.6;aL2=0.9+k*0.5;aR1=-2.4+k*0.6;aR2=-0.9+k*0.5;
    lL1=0.28+k*0.12;lL2=0.1-Math.max(0,k)*0.35;lR1=-0.28+k*0.12;lR2=-0.1+Math.max(0,-k)*0.35;}
  else if(m==="wave"){k=Math.sin(t*6);bob=Math.sin(t*2)*0.08;aR1=-2.6;aR2=-0.6+k*0.55;aL1=0.3;aL2=0.15;lean=Math.sin(t*2)*0.04;}
  else if(m==="jump"){var up=Math.sin(((t*1.6)%1)*Math.PI);jump=up*1.6;aL1=0.4+up*2.2;aR1=-0.4-up*2.2;aL2=0.3;aR2=-0.3;
    lL1=0.3*up+0.1;lR1=-0.3*up-0.1;lL2=-up*0.6;lR2=up*0.6;}
  x.clearRect(0,0,w,h);
  var hip=P(w/2,h*0.6-(bob+jump)*s);
  var neck=P(hip.x-Math.sin(lean)*3.2*s,hip.y-Math.cos(lean)*3.2*s);
  var head=P(neck.x-Math.sin(lean)*1.1*s,neck.y-Math.cos(lean)*1.1*s);
  function limb(root,a1,a2,l1,l2){var e=seg(root,l1,a1);return [root,e,seg(e,l2,a1+a2)];}
  var parts=[limb(neck,aL1,aL2,1.6*s,1.5*s),limb(neck,aR1,aR2,1.6*s,1.5*s),limb(hip,lL1,lL2,2*s,2*s),limb(hip,lR1,lR2,2*s,2*s)];
  x.lineCap="round";x.lineJoin="round";x.strokeStyle=o.color;x.fillStyle=o.color;x.lineWidth=Math.max(2,o.width*s/14);
  x.shadowColor=o.color;x.shadowBlur=o.glow?o.glow*dpr:0;
  x.beginPath();x.moveTo(hip.x,hip.y);x.lineTo(neck.x,neck.y);
  for(var i=0;i<parts.length;i++){x.moveTo(parts[i][0].x,parts[i][0].y);x.lineTo(parts[i][1].x,parts[i][1].y);x.lineTo(parts[i][2].x,parts[i][2].y);}
  x.stroke();
  x.beginPath();x.arc(head.x,head.y,0.85*s,0,Math.PI*2);if(o.head==="fill")x.fill();else x.stroke();
  this.n++;c.setAttribute("data-frame",String(this.n));
};
for(var i=0;i<cs.length;i++)figs.push(new Fig(cs[i]));
function drawAll(){for(var i=0;i<figs.length;i++)if(figs[i].seen)figs[i].draw();}
function anySeen(){for(var i=0;i<figs.length;i++)if(figs[i].seen)return true;return false;}
function tick(ms){raf=0;if(last!==null)clock+=Math.min(0.1,(ms-last)/1000);last=ms;drawAll();
  if(playing&&anySeen())raf=window.requestAnimationFrame(tick);else last=null;}
function go(){if(!raf&&playing)raf=window.requestAnimationFrame(tick);}
function show(){
  if(box)box.setAttribute("data-playing",playing?"true":"false");
  if(btn){btn.textContent=btn.getAttribute(playing?"data-pause":"data-play");}
}
if("IntersectionObserver" in window){
  var io=new IntersectionObserver(function(es){for(var j=0;j<es.length;j++){for(var q=0;q<figs.length;q++)if(figs[q].c===es[j].target){
    figs[q].seen=es[j].isIntersecting;if(figs[q].seen)figs[q].draw();}}go();});
  for(var q=0;q<figs.length;q++){figs[q].seen=false;io.observe(figs[q].c);}
}
if(btn){btn.hidden=false;btn.addEventListener("click",function(){playing=!playing;show();if(playing)go();});}
window.addEventListener("resize",drawAll);
show();drawAll();go();
})();
