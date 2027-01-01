'use strict';
const by=id=>document.getElementById(id),en=document.documentElement.lang==='en',tr=(ru,us)=>en?us:ru;
const project='Alexandr-Evil/BattSkyra',repo='https://github.com/'+project,api='https://api.github.com/repos/'+project;
const root=document.documentElement,light=()=>root.classList.contains('light');
function screenshot(day){by('screenLink').href=by('screen').src=day?'widgets-light.png':'widgets-dark.png'}
function theme(){screenshot(light());by('popup').src=light()?'card-light144.png':'card-dark144.png';by('theme').setAttribute('aria-pressed',String(light()))}
theme();by('theme').onclick=()=>{root.classList.toggle('light');theme();try{localStorage.battTheme=light()?'light':'dark'}catch{}};
by('flip').onclick=()=>screenshot(!by('screen').src.endsWith('light.png'));
const sample=by('sample'),demo=sample.closest('.demo');
function show(open){demo.classList.toggle('closed',!open);sample.setAttribute('aria-expanded',String(open));by('popup').setAttribute('aria-hidden',String(!open))}
sample.onclick=()=>show(demo.classList.contains('closed'));
sample.onpointerenter=e=>{if(e.pointerType==='mouse')show(true)};
demo.onpointerleave=e=>{if(e.pointerType==='mouse'&&demo.dataset.used)show(false)};
sample.onpointerleave=e=>{if(e.pointerType==='mouse')demo.dataset.used='1'};
sample.onkeydown=e=>{if(e.key==='Escape')show(false)};
sample.title=tr('Нажмите, чтобы скрыть или показать прогноз','Click to show or hide the forecast');
const node=(tag,txt)=>{const n=document.createElement(tag);n.textContent=txt;return n};
const norm=s=>s.toLowerCase().replace(/[^a-z0-9а-яё一-龥]+/gu,'');
const data=(window.battDevices||[]).map(row=>({row,key:norm(row.join(' '))}));let limit=5;
function search(){const words=by('search').value.trim().split(/\s+/).map(norm);const rows=data.filter(d=>words.every(w=>d.key.includes(w)));
 by('results').replaceChildren();by('counts').textContent=rows.length?tr('Записей в каталоге: ','Catalogue entries: ')+rows.length:tr('Совпадений нет. Попробуйте название бренда или ID приёмника.','No matches. Try a brand or receiver ID.');
 for(const {row:[brand,models,notes]} of rows.slice(0,limit)){
 const entry=document.createElement('details');entry.lang='en';entry.append(node('summary',brand+' · '+models.slice(0,76)+(models.length>76?'…':'')),node('p',models),node('p',notes));by('results').append(entry)}
 by('more').hidden=rows.length<=limit;
}
by('search').oninput=()=>{limit=5;search()};by('more').onclick=()=>{limit+=10;search()};search();
async function get(suffix){const c=new AbortController(),timer=setTimeout(()=>c.abort(),9000);try{const r=await fetch(api+suffix,{signal:c.signal,credentials:'omit',referrerPolicy:'no-referrer'});if(!r.ok)throw Error(r.status);return await r.json()}finally{clearTimeout(timer)}}
const count=n=>n.toLocaleString(en?'en-US':'ru-RU');
function stat(txt,url){let el=node('a',txt);el.href=url;by('stats').append(el)}
get('').then(info=>{if(Number.isInteger(info.stargazers_count))stat('☆ '+count(info.stargazers_count)+' GitHub',repo+'/stargazers')}).catch(()=>{});
function versionOrder(a,b){const x=a.tag_name.slice(1).split('.'),y=b.tag_name.slice(1).split('.');for(let i=0;i<3;i++)if(+x[i]!==+y[i])return +y[i]-x[i];return 0}
function renderReleases(list){
 const rows=list.filter(r=>!r.draft&&/^v[0-9]+\.[0-9]+\.[0-9]+$/.test(r.tag_name)&&Array.isArray(r.assets)).sort(versionOrder);
 if(!rows.length)return;
 const file=(r,setup)=>r.assets.find(a=>a.state==='uploaded'&&a.name===(setup?'BattSkyra-Setup-'+r.tag_name.slice(1)+'.exe':'BattSkyra-'+r.tag_name.slice(1)+'-windows-x64.zip'));
 const latest=rows.find(r=>file(r,true)&&file(r,false));
 const label=r=>r.tag_name+(r.prerelease?({'v0.9.0':' RC1','v0.9.1':' RC2'}[r.tag_name]||''):'')+(r.prerelease?' · Pre-release':' · '+tr('Стабильная','Stable'));
 const date=r=>new Date(r.published_at).toLocaleDateString(en?'en-GB':'ru-RU');
 const page=r=>repo+'/releases/tag/'+r.tag_name;
 if(latest&&versionOrder(latest,{tag_name:'v0.9.1'})<=0){
  const setup=file(latest,true),zip=file(latest,false),base=repo+'/releases/download/'+latest.tag_name+'/';
  by('version').href=page(latest);by('version').textContent=label(latest);by('setup').href=base+setup.name;by('zip').href=base+zip.name;
  by('size').textContent=' · '+count(Math.round(setup.size/1048576*10)/10)+tr(' МБ',' MB')+' · '+date(latest);
 }
 let total=0;for(const r of rows)for(const a of [file(r,true),file(r,false)])if(a)total+=a.download_count;
 stat('↓ '+tr('Скачиваний: ','Downloads: ')+count(total),repo+'/releases');
 by('history').replaceChildren();for(const r of rows.slice(0,6)){
 const el=node('a',label(r));el.href=page(r);el.className='release';const note=en?date(r):date(r)+' · '+(r.name||'').replace(/^BattSkyra [0-9.]+ [—–-] /,'');el.append(node('span',note),node('b','↗'));by('history').append(el);
 }
}
get('/releases?per_page=100').then(renderReleases).catch(()=>{});
