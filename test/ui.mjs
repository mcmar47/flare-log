import {spawn} from "node:child_process"; import fs from "node:fs"
const ch=spawn("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",["--headless=new","--remote-debugging-port=9333","--user-data-dir="+process.cwd()+"/test/cprof2","--use-fake-ui-for-media-stream","--use-fake-device-for-media-stream","--window-size=430,1100","about:blank"],{stdio:"ignore"})
try{ let t; for(let i=0;i<40&&!t;i++){await new Promise(r=>setTimeout(r,250)); t=await fetch("http://localhost:9333/json").then(r=>r.json()).then(l=>l.find(x=>x.type=="page")).catch(()=>0)}
const ws=new WebSocket(t.webSocketDebuggerUrl); await new Promise(r=>ws.onopen=r); let k=0; const w={}; ws.onmessage=m=>{m=JSON.parse(m.data); if(m.id)w[m.id](m.result); else if(/exceptionThrown|entryAdded/.test(m.method))console.log(JSON.stringify(m.params).slice(0,400))}
const c=(method,params={})=>new Promise(r=>{w[++k]=r;ws.send(JSON.stringify({id:k,method,params}))}); const ev=async x=>(await c("Runtime.evaluate",{expression:x,awaitPromise:true,returnByValue:true})).result.value; const z=ms=>new Promise(r=>setTimeout(r,ms))
await c("Runtime.enable");await c("Log.enable");await c("Emulation.setDeviceMetricsOverride",{width:400,height:1150,deviceScaleFactor:2,mobile:true}); await c("Page.navigate",{url:"http://localhost:8798/"}); await z(1500)
await ev("document.getElementById('rec').click()"); await z(2500); console.log(await ev("rec.textContent+' | '+msg.textContent")); await ev("document.getElementById('rec').click()"); await z(2500)

console.log(await ev("msg.textContent")); await z(3000); console.log(await ev("document.querySelector('article').innerText.slice(0,260)"))
await ev("[...document.querySelectorAll('.scores button')].find(b=>b.ariaLabel=='Itching: 2 frequent').click()"); await z(500); await ev("document.querySelector('#complete button').click()"); await z(500)
console.log(await ev("[...document.querySelectorAll('[aria-pressed=true]')].map(b=>b.ariaLabel).join('|')+' | later: '+later.textContent+' | overflow '+(document.documentElement.scrollWidth>innerWidth)"))
fs.writeFileSync("test/ui1.png",Buffer.from((await c("Page.captureScreenshot")).data,"base64"))
await ev("document.querySelector('#notes details').open=true"); await z(200)
await ev("[...document.querySelectorAll('article button')].find(b=>b.textContent.startsWith('Looks')).click()"); await z(900); console.log(await ev("document.querySelector('article .muted').textContent+' | later hidden '+later.hidden")); await ev("document.querySelector('#notes details').open=true"); await z(200)
console.log("TOAST", await ev("toast.textContent??document.getElementById('toast').textContent"), "| ", await ev("ask.textContent+' '+sofar.textContent"))
await ev("tabHist.click()"); await z(900); console.log("HIST", await ev("hits.innerText.replaceAll('\\n',' / ')")); fs.writeFileSync("test/ui2.png",Buffer.from((await c("Page.captureScreenshot")).data,"base64"))
await ev("[...kinds.children].find(b=>b.textContent=='Suspicions').click()"); await z(700); console.log("SUSP", await ev("hits.querySelectorAll('.hit').length")); await ev("hits.querySelector('.hit').click()"); await z(700); console.log("NOTE", await ev("hits.querySelector('article').innerText.slice(0,90)"))
await ev("kinds.children[0].click()"); await ev("q.value='zzz';q.oninput()"); await z(1000); console.log("NONE", await ev("hits.innerText")); await ev("q.value='strawb'; q.oninput()"); await z(1000); console.log("FOUND", await ev("hits.querySelectorAll('.hit').length+' overflow '+(document.documentElement.scrollWidth>innerWidth)"))
await ev("tabHome.click()"); await z(700); await ev("checkin.open=true"); await ev("checkin.scrollIntoView()"); await z(200)
fs.writeFileSync("test/ui.png",Buffer.from((await c("Page.captureScreenshot")).data,"base64"))
}finally{ch.kill()}
process.exit(0)
