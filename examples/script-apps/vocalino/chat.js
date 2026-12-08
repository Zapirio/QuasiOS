// Vocalino talks: Wikipedia searches, and a chat when what was said is not a command.
// - Wikipedia: "cerca ...", "chi è ...", "cos'è ..." (free, no key; in the voice's language).
// - Local chat: a very small AI (Qwen2.5 0.5B Instruct, Apache 2.0, ~500 MB from Hugging Face),
//   run by transformers.js on THIS phone or PC, without a GPU (the QuasiPC's page is http: no
//   WebGPU). Slow (10-30 s an answer on a PC) and a bit silly, but nothing leaves the device.
// - Claude: Anthropic's API with the user's own key (kept on the QuasiPC, given only to the
//   master's page), through the official SDK in browser mode. Optional web search.
// Loaded after voice.js (it uses L, E, V, NAS, place, face, vstat, sleep, esc, $).
let CHAT=[];                                   // the last turns of the conversation (both chats)
const CHATMAX=8;
function chatPush(q,a){CHAT.push({role:'user',content:q},{role:'assistant',content:a});while(CHAT.length>CHATMAX)CHAT.shift()}
const chatOn=()=>V.vc.chat=='local'||(V.vc.chat=='claude'&&!!AIKEY);
// spoken and shown on a small screen: plain text, short
function plain(t){return String(t||'').replace(/```[\s\S]*?```/g,'').replace(/^\s*(?:[-•+]|\d+[.)])\s+/gm,'').replace(/[*_#`>|]/g,'').replace(/\[([^\]]+)\]\([^)]+\)/g,'$1').replace(/\s+/g,' ').trim()}
// the first n sentences; a sentence ends with . ! ? before a capital letter or the end ("a.C. a Roma" and "3.5" are no ends)
// cut: drop an unfinished tail (the small AI stops in the middle of a word)
function sentences(t,n,cut){const re=/[.!?…]+["»)]?(?=\s+["«(]?[A-ZÀ-ÖØ-Þ0-9]|\s*$)/g,ends=[];let m;
 while((m=re.exec(t))&&ends.length<n)ends.push(m.index+m[0].length);
 return ends.length>=n||(cut&&ends.length)?t.slice(0,ends[ends.length-1]).trim():t}
// ---- Wikipedia
async function wiki(q){const lg=V.vc.lang=='en'?'en':'it';q=q.replace(/[’‘`´]/g,"'").trim().replace(/[?.!]+$/,'').replace(/^(il|lo|la|i|gli|le|un|uno|una|the|a|an)\s+/i,'').replace(/^(l'|un'|dell'|dello |della |del )/i,'').trim();if(!q)return L('Cosa cerco?','What should I look up?');
 const s=await(await fetch(`https://${lg}.wikipedia.org/w/api.php?action=opensearch&format=json&origin=*&limit=3&namespace=0&search=`+encodeURIComponent(q))).json();
 for(const title of (s&&s[1]||[]).slice(0,3)){   // the first that is an article (not a list of meanings)
  const p=await(await fetch(`https://${lg}.wikipedia.org/api/rest_v1/page/summary/`+encodeURIComponent(title.replace(/ /g,'_')))).json();
  if(!p.extract||p.type=='disambiguation')continue;
  let t=sentences(plain(p.extract),2);if(t.length>420)t=t.slice(0,417).replace(/\s\S*$/,'')+'...';
  return t+L(' (da Wikipedia)',' (from Wikipedia)')}
 return null}
async function wikiSearch(q,raw){const w=await wiki(q).catch(()=>null);if(w)return w;
 if(chatOn())return chatAnswer((raw||q).trim());   // the question as asked
 return L('Non ho trovato niente su "','I found nothing about "')+q.trim().slice(0,60)+'".'}
// ---- what the AI knows of the moment (time, place)
function context(){const d=new Date(),p=place()||{};
 return 'Now it is '+d.toLocaleString(V.vc.lang=='en'?'en-GB':'it-IT',{weekday:'long',day:'numeric',month:'long',year:'numeric',hour:'2-digit',minute:'2-digit'})+(p.name?', the user is in '+p.name:'')+'.'}
const PERSONA=()=>'You are Vocalino, a small, friendly and a little funny desk companion. You live in the QuasiPC, a tiny computer whose screen shows your two eyes. '+
 'Your answers are spoken aloud by a speech synthesizer and shown on a small screen: write plain text only (no markdown, lists, links or emoji), one to three short sentences. '+
 'Always answer in '+(V.vc.lang=='en'?'English':'Italian')+'. '+context();
// ---- the local chat (a worker of its own: the model stays loaded while the page is open)
const LCODE=`let T,G;
self.onmessage=async e=>{const d=e.data;try{
 if(!T){T=await import('https://cdn.jsdelivr.net/npm/@huggingface/transformers@4.3.2/+esm');T.env.allowLocalModels=false;T.env.useBrowserCache=false}
 if(!G){const seen={};G=await T.pipeline('text-generation','onnx-community/Qwen2.5-0.5B-Instruct',{dtype:'q8',device:'wasm',
   progress_callback:p=>{if(p.status=='progress'&&p.total){seen[p.file]=[p.loaded,p.total];let a=0,b=0;for(const k in seen){a+=seen[k][0];b+=seen[k][1]}postMessage({load:a/b,mb:b/1e6})}}})}
 const o=await G(d.msgs,{max_new_tokens:70,do_sample:true,temperature:0.7,top_p:0.9,repetition_penalty:1.1});
 postMessage({id:d.id,text:o[0].generated_text.at(-1).content})}catch(x){postMessage({id:d.id,err:String(x&&x.message||x)})}}`;
let LW=null,lid=0,lAt=0;const lwait={};
function lworker(){if(LW)return LW;LW=new Worker(URL.createObjectURL(new Blob([LCODE],{type:'text/javascript'})));
 LW.onmessage=e=>{const d=e.data;if(d.load!==undefined){if(Date.now()-lAt<1000&&d.load<1)return;lAt=Date.now();
   vstat('Downloading the chat AI: '+Math.round(d.load*100)+'% of '+Math.round(d.mb)+' MB (only the first time)');face('think','DOWNLOADING THE CHAT AI... '+Math.round(d.load*100)+'%');return}
  const w=lwait[d.id];if(w){delete lwait[d.id];d.err?w[1](new Error(d.err)):w[0](d.text)}};
 LW.onerror=e=>{for(const k in lwait){lwait[k][1](new Error(e.message||'worker'));delete lwait[k]}LW=null};return LW}
const SHOTS=()=>V.vc.lang=='en'?[{role:'user',content:'Tell me something.'},{role:'assistant',content:'Did you know octopuses have three hearts? I have none, but lots of friendliness!'}]
 :[{role:'user',content:'Dimmi qualcosa.'},{role:'assistant',content:'Sai che i polpi hanno tre cuori? Io non ne ho, ma ho tanta simpatia!'}];
let lq=Promise.resolve();   // one question at a time: the model loads once, and answers in turn
function localChat(q){const r=lq.then(()=>localOne(q));lq=r.catch(()=>{});return r}
async function localOne(q){const id=++lid,t0=Date.now();vstat('The small AI is thinking (it takes a while)...');
 const msgs=[{role:'system',content:PERSONA()},...SHOTS(),...CHAT,{role:'user',content:q}];
 const a=await new Promise((y,n)=>{lwait[id]=[y,n];lworker().postMessage({id,msgs})});
 vstat('Answered in '+((Date.now()-t0)/1000).toFixed(0)+' s');return a}
// ---- Claude (Anthropic's official SDK, in browser mode: the key is this user's own)
let AIKEY='',AN=null,ANT=null;
async function claude(q){
 if(!AN){ANT=await import('https://cdn.jsdelivr.net/npm/@anthropic-ai/sdk@1.18.0/+esm');AN=new ANT.default({apiKey:AIKEY,dangerouslyAllowBrowser:true})}
 const p={model:V.vc.cmodel,max_tokens:4096,system:PERSONA(),output_config:{effort:'low'},messages:[...CHAT,{role:'user',content:q}]};
 if(V.vc.cmodel!='claude-haiku-5-5'){p.betas=['server-side-fallback-2026-07-01'];p.fallbacks='default'}   // a declined request is tried again by the API
 if(V.vc.web)p.tools=[{type:'web_search_20260318',name:'web_search',max_uses:2}];
 let r;
 for(let i=0;i<3;i++){r=p.betas?await AN.beta.messages.create(p):await AN.messages.create(p);   // pause_turn: the search goes on
  if(r.stop_reason!='pause_turn')break;p.messages=[...p.messages,{role:'assistant',content:r.content}]}
 if(r.stop_reason=='refusal')return L('Su questo preferisco non rispondere.','I would rather not answer that.');
 return r.content.filter(b=>b.type=='text').map(b=>b.text).join('')}
function claudeErr(e){const A=ANT||{};
 if(A.AuthenticationError&&e instanceof A.AuthenticationError)return L('La chiave di Claude non è valida.','The Claude key is not valid.');
 if(A.PermissionDeniedError&&e instanceof A.PermissionDeniedError)return L('Claude non mi lascia: controlla la chiave e il credito.','Claude refuses: check the key and the credit.');
 if(A.RateLimitError&&e instanceof A.RateLimitError)return L('Troppe domande a Claude: riprova tra poco.','Too many questions to Claude: try again soon.');
 if(A.APIConnectionError&&e instanceof A.APIConnectionError)return L('Non raggiungo Claude: internet?','I can\'t reach Claude: internet?');
 if(A.APIError&&e instanceof A.APIError&&e.status>=500)return L('Claude è molto occupato ora: riprova tra poco.','Claude is very busy now: try again soon.');
 if(A.APIError&&e instanceof A.APIError)return L('Claude ha risposto con un errore ','Claude answered with an error ')+(e.status||'')+'.';
 return L('Non ci riesco: ','I can\'t: ')+(e.message||e)}
// ---- the chat, for what is not a command
async function chatAnswer(q){let a;
 try{a=V.vc.chat=='claude'&&AIKEY?await claude(q):await localChat(q)}
 catch(e){return V.vc.chat=='claude'?claudeErr(e):L('La piccola AI si è inceppata: ','The small AI got stuck: ')+e.message}
 a=V.vc.chat=='claude'?sentences(plain(a),3):sentences(plain(a),2,true);a=a||L('Mmm... non so cosa dire.','Hmm... I don\'t know what to say.');
 chatPush(q,a);return a}
// ---- settings
async function aiLoad(){try{AIKEY=(await qa.post('/ai',{})).key||''}catch(e){AIKEY=null}   // null: not the master
 $('aino').classList.toggle('hide',AIKEY!==null);$('aik').closest('.srch').classList.toggle('hide',AIKEY===null);
 $('aik').value=AIKEY?AIKEY.slice(0,10)+'••••••••':'';drawChat()}
function drawChat(){const c=V.vc.chat||'off';document.querySelectorAll('input[name=chat]').forEach(r=>r.checked=r.value==c);
 $('aic').classList.toggle('hide',c!='claude');$('vcm').value=V.vc.cmodel||'claude-opus-5-5';$('vweb').checked=!!V.vc.web;
 $('ais').textContent=c=='claude'?(AIKEY?'Key saved: Claude answers what is not a command.':AIKEY===null?'Only the QuasiPC\'s owner can use Claude here.':'Paste your API key below.'):''}
async function chatSet(o){await vset(o);if('chat' in o||'cmodel' in o)AN=null;drawChat()}
async function aiSave(){const k=$('aik').value.trim();if(k.includes('•'))return qa.toast('Paste the whole key',1);
 if(k&&!/^sk-ant-[\w-]+$/.test(k))return qa.toast('That is not an Anthropic API key (it starts with sk-ant-)',1);
 try{AIKEY=(await qa.post('/ai',{key:k})).key||'';AN=null;$('aik').value=AIKEY?AIKEY.slice(0,10)+'••••••••':'';drawChat();qa.toast(k?'Key saved on the QuasiPC':'Key removed')}catch(e){qa.toast(e.message,1)}}
async function aiTest(){if(!AIKEY)return qa.toast('First the key',1);vstat('Asking Claude...');
 try{const a=await claude(V.vc.lang=='en'?'Say hello in five words.':'Salutami in cinque parole.');vstat('Claude answered: '+plain(a))}catch(e){vstat(claudeErr(e),1)}}
