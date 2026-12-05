// The library page of the website (docs/library.html, WP-18): browse, search and filter the public clips of the
// reference library, play a small stick-figure preview of a clip, read its licence and credit, download its BVH.
// The clip list is docs/library_page/clips.json, built by tools/site/build_library.py; the website build copies it, this
// script and the BVH files to library/ next to the page. Texts come from the page's JSON block "i18n" (keys starting with lib_).
// Licensed under the GNU General Public License version 2 or later.
(function(){
'use strict';
var I18N=JSON.parse(document.getElementById('i18n').textContent);
var PAGE=48;
var root=document.getElementById('browse');
if(!root)return;
var els={q:root.querySelector('#q'),source:root.querySelector('#source'),tag:root.querySelector('#tag'),count:root.querySelector('#count'),
  grid:root.querySelector('#grid'),more:root.querySelector('#more'),status:root.querySelector('#lib-status')};
var data=null,shown=PAGE,cache={},players=[];
var reduced=window.matchMedia&&window.matchMedia('(prefers-reduced-motion: reduce)').matches;

function code(){var a=document.querySelector('article.on');if(a&&I18N[a.id])return a.id;var h=location.hash.slice(1);return I18N[h]?h:'en';}
function t(k,o){var m=I18N[code()]||I18N.en,s=m[k]!==undefined?m[k]:I18N.en[k];
  return o?s.replace(/\{(\w+)\}/g,function(_,n){return o[n];}):s;}
function num(v,d){try{return v.toLocaleString(I18N[code()].lang,{minimumFractionDigits:d,maximumFractionDigits:d});}catch(e){return v.toFixed(d);}}
function el(tag,cls,text){var e=document.createElement(tag);if(cls)e.className=cls;if(text!==undefined)e.textContent=text;return e;}

// ---- BVH: read the joints and frames, and turn a frame into joint positions ----
function parseBVH(txt){
  var lines=txt.split(/\r?\n/),joints=[],stack=[],nch=0,i=0;
  for(;i<lines.length;i++){
    var p=lines[i].trim().split(/\s+/),w=p[0];
    if(w==='ROOT'||w==='JOINT'||w==='End'){joints.push({parent:stack.length?stack[stack.length-1]:-1,off:[0,0,0],ch:[],ci:0});}
    else if(w==='{'){stack.push(joints.length-1);}
    else if(w==='}'){stack.pop();}
    else if(w==='OFFSET'){joints[joints.length-1].off=[+p[1],+p[2],+p[3]];}
    else if(w==='CHANNELS'){var j=joints[joints.length-1];j.ci=nch;j.ch=p.slice(2,2+(+p[1]));nch+=j.ch.length;}
    else if(w==='MOTION'){break;}
  }
  var frames=0,ft=1/30,rows=[];
  for(i++;i<lines.length;i++){
    var l=lines[i].trim();if(!l)continue;
    if(/^Frames:/i.test(l)){frames=parseInt(l.split(':')[1],10);continue;}
    if(/^Frame Time:/i.test(l)){ft=parseFloat(l.split(':')[1])||ft;continue;}
    var v=l.split(/\s+/).map(Number);if(v.length>=nch)rows.push(v);
  }
  if(!joints.length||!rows.length)throw new Error('not a BVH file');
  return {joints:joints,rows:rows.slice(0,frames||rows.length),ft:ft};
}
function mul(a,b){var r=new Array(9);for(var i=0;i<3;i++)for(var j=0;j<3;j++)r[i*3+j]=a[i*3]*b[j]+a[i*3+1]*b[3+j]+a[i*3+2]*b[6+j];return r;}
function rot(axis,deg){var a=deg*Math.PI/180,c=Math.cos(a),s=Math.sin(a);
  if(axis==='X')return [1,0,0,0,c,-s,0,s,c];if(axis==='Y')return [c,0,s,0,1,0,-s,0,c];return [c,-s,0,s,c,0,0,0,1];}
function app(m,v){return [m[0]*v[0]+m[1]*v[1]+m[2]*v[2],m[3]*v[0]+m[4]*v[1]+m[5]*v[2],m[6]*v[0]+m[7]*v[1]+m[8]*v[2]];}
function pose(b,row){
  var n=b.joints.length,R=new Array(n),P=new Array(n);
  for(var j=0;j<n;j++){
    var J=b.joints[j],m=[1,0,0,0,1,0,0,0,1],off=J.off.slice();
    for(var c=0;c<J.ch.length;c++){var name=J.ch[c],v=row[J.ci+c];
      if(name.charAt(1)==='p'){off[name==='Xposition'?0:name==='Yposition'?1:2]+=v;}else{m=mul(m,rot(name.charAt(0),v));}}
    if(J.parent<0){R[j]=m;P[j]=off;}
    else{var pr=R[J.parent],pp=P[J.parent],o=app(pr,off);R[j]=mul(pr,m);P[j]=[pp[0]+o[0],pp[1]+o[1],pp[2]+o[2]];}
  }
  return P;
}
// every frame as screen-ready points: seen from the front and a little from the side, the root kept in the middle
var YAW=-30*Math.PI/180,CY=Math.cos(YAW),SY=Math.sin(YAW);
function prepare(b){
  var out=[],minY=1e9,maxY=-1e9,maxX=0;
  // frame 0 of a Second Life BVH is the reference pose (T-pose or rest pose), not part of the move: skip it, and the
  // source's own T-pose right after it (the CMU clips: same hip position as frame 0)
  var first=b.rows.length>1?1:0,r0=b.rows[0];
  while(first<b.rows.length-1&&b.rows[first][0]===r0[0]&&b.rows[first][1]===r0[1]&&b.rows[first][2]===r0[2])first++;
  for(var f=first;f<b.rows.length;f++){
    var P=pose(b,b.rows[f]),rx=P[0][0],rz=P[0][2],pts=new Array(P.length);
    for(var j=0;j<P.length;j++){var x=P[j][0]-rx,z=P[j][2]-rz,sx=x*CY+z*SY;pts[j]=[sx,P[j][1]];
      if(P[j][1]<minY)minY=P[j][1];if(P[j][1]>maxY)maxY=P[j][1];if(Math.abs(sx)>maxX)maxX=Math.abs(sx);}
    out.push(pts);
  }
  return {frames:out,parents:b.joints.map(function(J){return J.parent;}),ft:b.ft,minY:minY,maxY:maxY,maxX:maxX};
}
function colours(c){var s=getComputedStyle(c);return {fg:s.getPropertyValue('--text').trim()||'#1C1E22',muted:s.getPropertyValue('--text-muted').trim()||'#535963',
  accent:s.getPropertyValue('--accent').trim()||'#1F63C9',bg:s.getPropertyValue('--surface-raised').trim()||'#E9EBEF'};}
function fit(canvas){var r=window.devicePixelRatio||1,w=canvas.clientWidth||160,h=canvas.clientHeight||160;
  if(canvas.width!==Math.round(w*r)||canvas.height!==Math.round(h*r)){canvas.width=Math.round(w*r);canvas.height=Math.round(h*r);}
  var g=canvas.getContext('2d');g.setTransform(r,0,0,r,0,0);return {g:g,w:w,h:h};}
function drawFrame(canvas,clip,f){
  var d=fit(canvas),g=d.g,k=colours(canvas),pad=10,hgt=Math.max(clip.maxY-clip.minY,1e-6),wid=Math.max(clip.maxX*2,1e-6);
  var s=Math.min((d.h-pad*2)/hgt,(d.w-pad*2)/wid),cx=d.w/2,base=d.h-pad-(d.h-pad*2-hgt*s)/2;
  g.clearRect(0,0,d.w,d.h);g.fillStyle=k.bg;g.fillRect(0,0,d.w,d.h);
  g.strokeStyle=k.muted;g.lineWidth=1;g.beginPath();g.moveTo(pad,base+.5);g.lineTo(d.w-pad,base+.5);g.stroke();
  var pts=clip.frames[f];g.strokeStyle=k.accent;g.lineWidth=2.5;g.lineCap='round';g.beginPath();
  for(var j=0;j<pts.length;j++){var p=clip.parents[j];if(p<0)continue;
    g.moveTo(cx+pts[p][0]*s,base-(pts[p][1]-clip.minY)*s);g.lineTo(cx+pts[j][0]*s,base-(pts[j][1]-clip.minY)*s);}
  g.stroke();
  // a dot on the hip, so the eye finds the middle of the figure
  g.fillStyle=k.fg;g.beginPath();g.arc(cx+pts[0][0]*s,base-(pts[0][1]-clip.minY)*s,3,0,Math.PI*2);g.fill();
}
function drawIdle(canvas){
  var d=fit(canvas),g=d.g,k=colours(canvas),cx=d.w/2,cy=d.h/2,r=Math.min(d.w,d.h)*.16;
  g.clearRect(0,0,d.w,d.h);g.fillStyle=k.bg;g.fillRect(0,0,d.w,d.h);
  g.fillStyle=k.muted;g.beginPath();g.moveTo(cx-r*.6,cy-r);g.lineTo(cx+r,cy);g.lineTo(cx-r*.6,cy+r);g.closePath();g.fill();
}
function load(clip){
  if(!cache[clip.id]){
    cache[clip.id]=fetch('library/bvh/'+clip.file).then(function(r){if(!r.ok)throw new Error(String(r.status));return r.text();})
      .then(function(txt){return prepare(parseBVH(txt));});
    cache[clip.id].catch(function(){delete cache[clip.id];});
  }
  return cache[clip.id];
}

// ---- one player per card ----
function Player(btn,canvas,clip){this.btn=btn;this.canvas=canvas;this.clip=clip;this.on=false;this.pinned=false;this.raf=0;this.data=null;}
Player.prototype.start=function(){
  var me=this;if(me.on)return;me.on=true;me.btn.setAttribute('data-playing','true');
  load(me.clip).then(function(d){me.data=d;if(!me.on){drawFrame(me.canvas,d,0);return;}
    var t0=performance.now(),n=d.frames.length;
    var step=function(now){if(!me.on)return;var f=Math.floor(Math.max(0,now-t0)/1000/d.ft)%n;drawFrame(me.canvas,d,f);me.btn.setAttribute('data-frame',String(f));me.raf=requestAnimationFrame(step);};
    me.raf=requestAnimationFrame(step);
  }).catch(function(){me.stop(true);me.btn.setAttribute('data-error','true');me.btn.title=t('lib_preview_error');});
};
Player.prototype.stop=function(force){
  if(this.pinned&&!force)return;this.on=false;cancelAnimationFrame(this.raf);this.btn.setAttribute('data-playing','false');
  if(this.data)drawFrame(this.canvas,this.data,0);
};
Player.prototype.toggle=function(){
  this.pinned=!this.pinned;this.btn.setAttribute('aria-pressed',this.pinned?'true':'false');
  if(this.pinned)this.start();else this.stop(true);
};

// ---- the list ----
function matches(c,terms,src,tag){
  if(src&&c.source!==src)return false;
  if(tag&&c.tags.indexOf(tag)<0)return false;
  var hay=(c.name+' '+c.description+' '+c.tags.join(' ')+' '+c.id).toLowerCase();
  for(var i=0;i<terms.length;i++)if(hay.indexOf(terms[i])<0)return false;
  return true;
}
function card(c){
  var s=data.sources[c.source],li=el('li','clip');li.setAttribute('data-id',c.id);
  var btn=el('button','pv');btn.type='button';btn.setAttribute('aria-pressed','false');btn.setAttribute('aria-label',t('lib_play',{name:c.name}));
  var canvas=el('canvas');canvas.setAttribute('aria-hidden','true');btn.appendChild(canvas);li.appendChild(btn);
  var p=new Player(btn,canvas,c);players.push(p);
  btn.addEventListener('click',function(){p.toggle();});
  if(!reduced){btn.addEventListener('mouseenter',function(){p.start();});btn.addEventListener('mouseleave',function(){p.stop(false);});}
  li.appendChild(el('h3','',c.name));
  li.appendChild(el('p','desc',c.description));
  li.appendChild(el('p','meta',t('lib_seconds',{s:num(c.duration_s,1)})+' · '+c.tags.join(', ')));
  var lic=el('p','lic');lic.appendChild(el('b','',t('lib_licence')+': '));
  var a=el('a','',t('lib_'+s.key));a.href=s.licence_url;a.rel='noopener';lic.appendChild(a);li.appendChild(lic);
  var from=el('p','lic');from.appendChild(el('b','',t('lib_from')+': '));
  var src=el('a','',s.name);src.href=s.url;src.rel='noopener';from.appendChild(src);li.appendChild(from);
  // the credit line is long and the same for every clip of a source: one click away, but on every card
  var cr=el('details','credit');cr.appendChild(el('summary','',t('lib_credit')));cr.appendChild(el('p','',s.credit));li.appendChild(cr);
  var dl=el('p','dl'),link=el('a','btn quiet',t('lib_dl'));link.href='library/bvh/'+c.file;link.setAttribute('download',c.file.split('/').pop());
  link.setAttribute('aria-label',t('lib_dl')+': '+c.name);dl.appendChild(link);
  dl.appendChild(el('span','small',' '+t('lib_kb',{n:num(Math.max(1,Math.round(c.bytes/1024)),0)})));li.appendChild(dl);
  return {li:li,player:p};
}
function render(){
  if(!data)return;
  for(var i=0;i<players.length;i++)players[i].stop(true);players=[];
  var terms=els.q.value.toLowerCase().split(/\s+/).filter(Boolean),src=els.source.value,tag=els.tag.value;
  var hits=data.clips.filter(function(c){return matches(c,terms,src,tag);});
  els.grid.textContent='';
  var made=[],frag=document.createDocumentFragment();
  hits.slice(0,shown).forEach(function(c){var k=card(c);frag.appendChild(k.li);made.push(k.player);});
  els.grid.appendChild(frag);
  made.forEach(function(p){drawIdle(p.canvas);});
  els.count.textContent=hits.length?t('lib_count',{n:num(hits.length,0),total:num(data.clips.length,0)}):t('lib_none');
  els.more.hidden=hits.length<=shown;
  els.more.textContent=t('lib_more',{n:num(Math.min(PAGE,hits.length-shown),0)});
}
function labels(){
  root.querySelectorAll('[data-t]').forEach(function(e){e.textContent=t(e.getAttribute('data-t'));});
  els.q.placeholder=t('lib_search_ph');
  var all=els.source.querySelector('option[value=""]');if(all)all.textContent=t('lib_all_sources');
  all=els.tag.querySelector('option[value=""]');if(all)all.textContent=t('lib_all_tags');
}
// the shared list sits inside the language that is shown, before its footer
function place(){var a=document.querySelector('article.on')||document.getElementById(code());if(!a)return;
  var f=a.querySelector('footer');if(root.parentNode!==a||root.nextElementSibling!==f)a.insertBefore(root,f);}
function relang(){place();labels();render();}

function fill(){
  var srcs=Object.keys(data.sources);
  srcs.forEach(function(k){var o=el('option','',data.sources[k].name);o.value=k;els.source.appendChild(o);});
  var tags={};data.clips.forEach(function(c){c.tags.forEach(function(g){tags[g]=(tags[g]||0)+1;});});
  Object.keys(tags).sort().forEach(function(g){var o=el('option','',g+' ('+tags[g]+')');o.value=g;els.tag.appendChild(o);});
}
var timer=0;
els.q.addEventListener('input',function(){clearTimeout(timer);timer=setTimeout(function(){shown=PAGE;render();},120);});
els.source.addEventListener('change',function(){shown=PAGE;render();});
els.tag.addEventListener('change',function(){shown=PAGE;render();});
els.more.addEventListener('click',function(){
  var first=els.grid.children.length;shown+=PAGE;render();
  var next=els.grid.children[first];if(next){var b=next.querySelector('button');if(b)b.focus();}
});
new MutationObserver(function(){relang();}).observe(document.documentElement,{attributes:true,attributeFilter:['lang']});
// a new theme: draw the cards that stand still again in the new colours (playing ones pick them up by themselves)
new MutationObserver(function(){players.forEach(function(p){if(!p.on){if(p.data)drawFrame(p.canvas,p.data,0);else drawIdle(p.canvas);}});})
  .observe(document.documentElement,{attributes:true,attributeFilter:['data-theme']});

root.hidden=false;place();labels();
els.status.textContent=t('lib_loading');
fetch('library/clips.json').then(function(r){if(!r.ok)throw new Error(String(r.status));return r.json();}).then(function(d){
  data=d;fill();labels();els.status.textContent='';els.status.hidden=true;render();document.body.setAttribute('data-ready','true');
}).catch(function(){els.status.textContent=t('lib_error');document.body.setAttribute('data-ready','error');});
})();
