// The page of the in-app YouTube player (TrailerYoutube.kt) with a stand-in for YouTube: no player while hidden, one after OK.
const {chromium}=require('playwright'),fs=require('fs'),assert=require('assert');
const k=fs.readFileSync(__dirname+'/../android/app/src/main/java/space/nuvio/nativelegacy/TrailerYoutube.kt','utf8');
const H=()=>(q=>q.slice(q.indexOf('"""')+3,q.lastIndexOf('"""')))(k.slice(k.indexOf('private fun pagina('))).replaceAll('$casa','https://com.x');
(async()=>{const b=await chromium.launch();
 for(const [nome,id,atraso] of [['prepared','',0],['prepared, OK before the script',"",400],['direct','abcDEF12345',0],['OK before the page','cedo',0]]){
 const p=await b.newPage(),erros=[];p.on('pageerror',e=>erros.push(String(e)));
 await p.addInitScript(alvo=>{window.ev=[];window.feitos=0;window.nuvio={video:()=>alvo,estado:(v,s)=>ev.push(['s',v,s]),erro:(v,c)=>ev.push(['e',v,c]),detalhe:()=>{}}},id&&'0 abcDEF12345');
 await p.route('**/*',async r=>{const u=r.request().url();
  if(u=='https://com.x/')return r.fulfill({contentType:'text/html',body:H()});
  if(u.includes('iframe_api')){await new Promise(f=>setTimeout(f,atraso));return r.fulfill({contentType:'text/javascript',body:`window.YT={Player:function(i,o){feitos++;window.op=o;let s=-1;const me=this;me.destroy=()=>{window.fora=(window.fora||0)+1};const set=x=>{s=x;o.events.onStateChange({data:x})};me.playVideo=()=>set(1);me.pauseVideo=()=>set(2);me.getPlayerState=()=>s;me.getCurrentTime=()=>20;me.seekTo=x=>{window.t=x};setTimeout(()=>o.events.onReady(),10)}};onYouTubeIframeAPIReady()`})}
  return r.abort()});
 if(id=='cedo')await p.evaluate(()=>window.comecar&&comecar('0 abcDEF12345'));p.goto('https://com.x/').catch(()=>{});await p.waitForTimeout(250);
 if(!id){assert.equal(await p.evaluate(()=>feitos),0,'player made while hidden');await p.evaluate(()=>window.comecar&&comecar('0 abcDEF12345'))}
 await p.waitForTimeout(500);await p.evaluate(()=>{alternar();alternar();andar(10)});
 const r=await p.evaluate(()=>({ev,t,feitos,id:op.videoId}));assert.deepEqual(r,{ev:[['s',0,1],['s',0,2],['s',0,1]],t:30,feitos:1,id:'abcDEF12345'});
 // refused: the next video in the same page, its own place in the list, and the old player's late news stay its own
 await p.evaluate(()=>{ev.length=0;const velho=op;velho.events.onError({data:150});comecar('1 xyzXYZ67890');velho.events.onStateChange({data:0})});await p.waitForTimeout(100);
 assert.deepEqual(await p.evaluate(()=>({ev,feitos,fora,id:op.videoId,p:!!document.getElementById('p')})),{ev:[['e',0,150],['s',0,0],['s',1,1]],feitos:2,fora:1,id:'xyzXYZ67890',p:true});
 assert.deepEqual(erros,[]);console.log(nome,'ok')}
 // YouTube's own page opened directly: its refusal is read, else the video's state; the remote's functions work
 const R=(q=>q.slice(q.indexOf('"""')+3,q.indexOf('"""',q.indexOf('"""')+3)))(k.slice(k.indexOf('private fun roteiroDireto('))).replaceAll('$qual','2');
 for(const [corpo,quer] of [['<div class="ytp-error">Video unavailable. Error 152-4</div>',[['r',2,'Video unavailable. Error 152-4']]],['<div>This video is unavailable<br>Error code: 153</div>',[['r',2,'Error code: 153']]],['<video></video><div>Sign in to confirm you’re not a bot</div>',[['s',2,2],['r',2,'bot: Sign in to confirm you’re not a bot']]],['<video></video>',[['s',2,2],['s',2,1]]]]){
  const p=await b.newPage();await p.setContent(corpo);
  await p.evaluate(()=>{window.ev=[];window.nuvio={estado:(v,s)=>ev.push(['s',v,s]),recusa:(v,t)=>ev.push(['r',v,t])};const e=document.querySelector('video');if(e){let P=true;Object.defineProperty(e,'paused',{get:()=>P});Object.defineProperty(e,'currentTime',{get:()=>P?0:5,set:x=>{window.t=x}});e.play=()=>{P=false};e.pause=()=>{P=true}}});
  await p.evaluate(R);await p.waitForTimeout(450);if(corpo=='<video></video>')await p.evaluate(()=>{alternar();andar(10)});await p.waitForTimeout(1500);
  assert.deepEqual(await p.evaluate(()=>ev),quer);if(corpo=='<video></video>')assert.equal(await p.evaluate(()=>t),15)}
 console.log('direct page ok');
 await b.close()})().catch(e=>{console.error(e);process.exit(1)});
