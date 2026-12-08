// Vocalino's voice. What is said becomes text with Whisper (a small speech AI, by OpenAI, run by
// transformers.js): on THIS phone or PC, in a worker, never on the board and never on a server.
// The model comes from Hugging Face the first time (tiny ~41 MB, base ~77 MB). Then the text is a
// command: this page does it (the radio, YouTube...) and answers, aloud and on the board's screen.
// Telegram: the master's page, while it is open, reads the bot's messages (text and voice notes)
// and answers there. Only the chats paired with a code from this page are listened to.
let NAS={place:{name:''},symbols:[]};   // what the NAS apps know: Weather's place, BTC etc.'s symbols
let V={vc:{lang:'it',model:'tiny',speak:true,place:{name:'',lat:0,lon:0},cmds:[]},mic:false,tg:{}},VLOG=[],TG=null,TGRUN=false,TGOFF=0,PAIR='',PAIRAT=0,leaseAt=0;
const TGID=Math.random().toString(36).slice(2,10),sleep=ms=>new Promise(r=>setTimeout(r,ms));
const L=(it,en)=>V.vc.lang=='en'?en:it;
const E=(it,en)=>en;   // the page speaks English as QuasiOS does: only what Vocalino says follows the voice's language
const face=(mode,text)=>qa.post('/face',text===undefined?{mode}:{mode,text}).catch(()=>{});
function vstat(t,bad){const e=$('vst');e.textContent=t||'';e.style.color=bad?'#fca5a5':''}
// ---- Whisper, in a worker (the model stays loaded while the page is open)
const WCODE=`let T,P,M;
self.onmessage=async e=>{const d=e.data;try{
 if(!T){T=await import('https://cdn.jsdelivr.net/npm/@huggingface/transformers@4.3.2/+esm');T.env.allowLocalModels=false;T.env.useBrowserCache=false}
 if(!P||M!=d.model){M=d.model;P=null;const seen={};
  P=await T.pipeline('automatic-speech-recognition','onnx-community/whisper-'+d.model,{dtype:{encoder_model:'q8',decoder_model_merged:'q8'},device:'wasm',
   progress_callback:p=>{if(p.status=='progress'&&p.total){seen[p.file]=[p.loaded,p.total];let a=0,b=0;for(const k in seen){a+=seen[k][0];b+=seen[k][1]}postMessage({load:a/b,mb:b/1e6})}}})}
 const o=await P(d.audio,{language:d.lang,task:'transcribe'});postMessage({id:d.id,text:o.text})}catch(x){postMessage({id:d.id,err:String(x&&x.message||x)})}}`;
let WK=null,wid=0,wq=Promise.resolve(),loadAt=0;const wwait={};
function worker(){if(WK)return WK;WK=new Worker(URL.createObjectURL(new Blob([WCODE],{type:'text/javascript'})));
 WK.onmessage=e=>{const d=e.data;if(d.load!==undefined){if(Date.now()-loadAt<1000&&d.load<1)return;loadAt=Date.now();vstat(E('Scarico l\'IA della voce: ','Downloading the voice AI: ')+Math.round(d.load*100)+E('% di ','% of ')+Math.round(d.mb)+' MB');face('think',E('SCARICO L\'IA... ','DOWNLOADING THE AI... ')+Math.round(d.load*100)+'%');return}
  const w=wwait[d.id];if(w){delete wwait[d.id];d.err?w[1](new Error(d.err)):w[0](d.text)}};
 WK.onerror=e=>{for(const k in wwait){wwait[k][1](new Error(e.message||'worker'));delete wwait[k]}WK=null};return WK}
async function pcm(blob){const ac=new(window.AudioContext||window.webkitAudioContext)();let a;
 try{a=await ac.decodeAudioData(await blob.arrayBuffer())}catch(e){throw new Error(E('Questo audio non si legge','This audio can\'t be read'))}finally{ac.close()}
 const n=Math.ceil(Math.min(a.duration,60)*16000),oc=new OfflineAudioContext(1,n,16000),s=oc.createBufferSource();s.buffer=a;s.connect(oc.destination);s.start();
 return (await oc.startRendering()).getChannelData(0)}
function transcribe(blob){const job=wq.then(async()=>{face('think','');vstat(E('Ascolto l\'audio...','Listening to the audio...'));
  const audio=await pcm(blob),id=++wid,t0=Date.now();
  const text=await new Promise((y,n)=>{wwait[id]=[y,n];worker().postMessage({id,audio,model:V.vc.model,lang:V.vc.lang=='en'?'english':'italian'},[audio.buffer])});
  vstat(E('Capito in ','Understood in ')+((Date.now()-t0)/1000).toFixed(1)+' s');return text.trim()});
 wq=job.catch(()=>{});return job}
// ---- the commands
const norm=t=>String(t||'').toLowerCase().normalize('NFD').replace(/[̀-ͯ]/g,'').replace(/[^a-z0-9\s]/g,' ').replace(/\s+/g,' ').trim();
const WAKE=/^(?:\S+\s){0,2}?[vfb]o?call?l?ino\b\s*/;
// a favourite or a saved video by its name ("metti virgin", "play rai radio 1")
const STOPW=/\b(radio|accendi|metti|avvia|la|il|lo|le|play|start|the|put|on|playlist|video|youtube|di|del|della|official|music|musica)\b/g;
const core=s=>norm(s).replace(STOPW,' ').replace(/\s+/g,' ').trim();
function findName(t,list,nameOf){const tc=' '+core(t)+' ';let best=null,bs=0;
 for(const x of list){const n=core(nameOf(x));if(!n)continue;if(tc.includes(' '+n+' '))return x;
  const sc=n.split(' ').filter(w=>w.length>=3&&tc.includes(' '+w+' ')).length;if(sc>bs){bs=sc;best=x}}return best}
const money=(n,c)=>n.toLocaleString(V.vc.lang=='en'?'en-GB':'it-IT',{maximumFractionDigits:n<10?2:0})+' '+c;
async function coin(id,label){const j=await(await fetch('https://api.coingecko.com/api/v3/simple/price?ids='+id+'&vs_currencies=eur,usd&include_24hr_change=true')).json();const x=j[id];if(!x)throw Error('CoinGecko');
 const ch=x.eur_24h_change||0;return label+': '+money(x.eur,'euro')+', '+money(x.usd,L('dollari','dollars'))+'. '+(Math.abs(ch)<0.05?L('Stabile in 24 ore','Steady in 24 hours'):(ch>0?'+':'')+ch.toFixed(1).replace('.',L(',','.'))+'% '+L('in 24 ore','in 24 hours'))+'.'}
const WMO={0:['sereno','clear sky'],1:['quasi sereno','mostly clear'],2:['poco nuvoloso','partly cloudy'],3:['coperto','overcast'],45:['nebbia','fog'],48:['nebbia','fog'],51:['pioviggine','drizzle'],53:['pioviggine','drizzle'],55:['pioviggine','drizzle'],61:['pioggia debole','light rain'],63:['pioggia','rain'],65:['pioggia forte','heavy rain'],71:['neve debole','light snow'],73:['neve','snow'],75:['neve forte','heavy snow'],80:['rovesci','showers'],81:['rovesci','showers'],82:['rovesci forti','heavy showers'],95:['temporale','thunderstorm'],96:['temporale con grandine','thunderstorm with hail'],99:['temporale con grandine','thunderstorm with hail']};
const place=()=>V.vc.place.name?V.vc.place:NAS.place;   // its own, or the one of the Weather app
async function weather(){const p=place()||{};if(!p.name)return L('Dimmi prima dove sei: nella scheda Voce, "Il tuo posto".','Tell me first where you are: in the Voice tab, "Your place".');
 const j=await(await fetch(`https://api.open-meteo.com/v1/forecast?latitude=${p.lat}&longitude=${p.lon}&current=temperature_2m,weather_code&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max&timezone=auto&forecast_days=1${p.unit=='F'?'&temperature_unit=fahrenheit':''}`)).json();
 const c=j.current,d=j.daily,w=(WMO[c.weather_code]||['',''])[V.vc.lang=='en'?1:0],r=Math.round;
 return L(`A ${p.name} ora ${r(c.temperature_2m)} gradi${w?', '+w:''}. Oggi da ${r(d.temperature_2m_min[0])} a ${r(d.temperature_2m_max[0])}, pioggia ${d.precipitation_probability_max[0]}%.`,
  `In ${p.name} now ${r(c.temperature_2m)} degrees${w?', '+w:''}. Today from ${r(d.temperature_2m_min[0])} to ${r(d.temperature_2m_max[0])}, rain ${d.precipitation_probability_max[0]}%.`)}
// prices of BTC etc.'s symbols: the board asks Yahoo Finance (browsers may not), the page waits
const CURW={USD:['dollari','dollars'],EUR:['euro','euros'],GBP:['sterline','pounds'],CHF:['franchi','francs'],JPY:['yen','yen']};
const symName=x=>(x.name||x.label||x.sym).replace(/\s+(USD|EUR|GBP)$/,'').replace(/,?\s+(Inc\.?|Corp\.?|Corporation|S\.p\.A\.?|SpA|N\.V\.|plc|PBC|Ltd\.?)$/i,'');
async function quotes(list){if(NAS.none)throw Error(L('serve QuasiOS 1.0.4','QuasiOS 1.0.4 is needed'));const t0=Date.now();let r;
 for(;;){r=(await qa.post('/quote',{syms:list.map(x=>x.sym)})).q;if(!r.some(x=>x.wait)||Date.now()-t0>15000)break;await sleep(1200)}
 return list.map((x,i)=>{const q=r[i]||{};if(!q.price)return symName(x)+': '+L('non lo so ora','not known now');
  const ch=q.prev?(q.price-q.prev)/q.prev*100:0,cw=CURW[q.cur]?CURW[q.cur][V.vc.lang=='en'?1:0]:(q.cur||'');
  return symName(x)+' '+money(q.price,cw)+(q.prev?', '+(Math.abs(ch)<0.05?L('fermo','steady'):(ch>0?'+':'')+ch.toFixed(1).replace('.',L(',','.'))+'%'):'')}).join('; ')+'.'}
function symFind(t){const tc=' '+t+' ';for(const x of NAS.symbols){const lb=norm(x.label);if(lb.length>=3&&tc.includes(' '+lb+' '))return x;
  if(norm(symName(x)).split(' ').some(w=>w.length>=4&&!['corp','group','holdings','index','trust','class'].includes(w)&&tc.includes(' '+w+' ')))return x}return null}
const hello=()=>{const h=new Date().getHours();return h<5?L('Buonanotte','Good night'):h<13?L('Buongiorno','Good morning'):h<18?L('Buon pomeriggio','Good afternoon'):L('Buonasera','Good evening')};
async function briefing(){const out=[hello()+'! '+L('Sono le ','It is ')+new Date().toLocaleTimeString(V.vc.lang=='en'?'en-GB':'it-IT',{hour:'2-digit',minute:'2-digit'})+'.'];
 if((place()||{}).name)out.push(await weather().catch(()=>''));
 if(NAS.symbols.length&&!NAS.none)out.push(await quotes(NAS.symbols).catch(()=>''));
 else out.push(await coin('bitcoin','Bitcoin').catch(()=>''));
 try{const s=await qa.get('/stats');out.push(s.heap>40000?L('Il QuasiPC sta bene.','The QuasiPC is fine.'):L('Il QuasiPC ha poca memoria libera.','The QuasiPC is low on memory.'))}catch(e){}
 return out.filter(Boolean).join(' ')}
async function stats(){const s=await qa.get('/stats'),h=s.uptime/3600|0,m=(s.uptime/60|0)%60,gb=n=>(n/1073741824).toFixed(1).replace('.',L(',','.'));
 const sig=!s.rssi?L('non sono sul Wi-Fi di casa','I am not on the home Wi-Fi'):s.rssi>-60?L('Wi-Fi ottimo','Wi-Fi great'):s.rssi>-72?L('Wi-Fi buono','Wi-Fi good'):L('Wi-Fi debole','Wi-Fi weak');
 return L(`Acceso da ${h?h+(h==1?' ora e ':' ore e '):''}${m} minut${m==1?'o':'i'}. Processore al ${s.cpu}%, memoria libera ${Math.round(s.heap/1024)} kilobyte.${s.sdtotal?` Scheda SD: ${gb(s.sdused)} giga usati su ${gb(s.sdtotal)}.`:''} ${sig}.`,
  `On for ${h?h+(h==1?' hour and ':' hours and '):''}${m} minute${m==1?'':'s'}. CPU at ${s.cpu}%, ${Math.round(s.heap/1024)} kilobytes of memory free.${s.sdtotal?` SD card: ${gb(s.sdused)} GB used of ${gb(s.sdtotal)}.`:''} ${sig}.`)}
const playing=()=>SRC=='yt'?(YS.st==1||YS.st==3):(ST=='play'||ST=='load');
function stopAll(){if(SRC=='yt'){if(YS.st==1||YS.st==3)qa.yt('pause')}else if(ST=='play'||ST=='load')toggle()}
let BYE=false;
async function handle(raw,depth){let t=norm(raw).replace(WAKE,'');const has=re=>re.test(t);depth=depth||0;
 if(!t)return L('Dimmi pure.','Yes?');
 if(depth<1)for(const c of V.vc.cmds){const w=norm(c.when);if(w&&t.includes(w)){const out=[c.say];
  for(const p of (c.run||'').split(/[;\n]/).map(x=>x.trim()).filter(Boolean))out.push(await handle(p,depth+1).catch(e=>e.message));return out.filter(Boolean).join(' ')}}
 if(has(/\b(arrivederci|addio|ciao ciao|a dopo|buonanotte|goodbye|bye|good night|see you)\b/)){BYE=true;return L('Ciao, a presto!','Bye, see you soon!')}
 if(has(/\b(stop|ferma\w*|basta|spegni\w*|pausa|pause|silenzio|zitt[oa]|shut up|turn (it )?off|quiet)\b/)){const was=playing();stopAll();return was?L('Fermato.','Stopped.'):L('Non suonava niente.','Nothing was playing.')}
 if(has(/^(cerca(mi)?|search( for)?|look up|parlami di|tell me about) /))return wikiSearch(sq(raw),raw);
 // "chi è...", "cos'è...": before the commands, or "chi è stato..." would be the stats
 if(has(/^(chi e|chi era|chi erano|chi sono|chi fu|cos e|cosa e|cosa sono|che cos e|che cosa e|che cosa sono|who is|who s|who was|who were|who are|what is|what s|what was|what are) /)&&!has(/^(what s|what is) the (time|date|weather)\b/))return wikiSearch(sq(raw),raw);
 if(has(/\b(volume|alza|abbassa|louder|quieter|turn (it )?up|turn (it )?down|piu forte|piu piano)\b/)){const n=t.match(/\b(\d{1,3})\b/);let v=+$('vol').value;
  v=n?Math.min(100,+n[1]):has(/\b(abbassa|quieter|down|piu piano)\b/)?v-15:v+15;v=Math.max(0,Math.min(100,v));$('vol').value=v;setVol(v);saveVol();return L('Volume ','Volume ')+v+'.'}
 if(has(/\b(prossim\w*|successiv\w*|next|avanti|skip|cambia)\b/)){next();return L('La prossima.','Next one.')}
 if(has(/\b(precedente|previous|indietro|go back)\b/)){prev();return L('Quella di prima.','The one before.')}
 if(has(/\b(meteo|weather|che tempo|tempo fa|piove|pioggia|rain|temperatur\w*|forecast)\b/))return weather();
 if(has(/\b(riepilogo|riassunto|briefing|situazione|resoconto|cosa c e di nuovo|novita|dashboard|summary|what s new|catch me up|my day)\b/))return briefing();
 if(has(/\b(titoli|borsa|azioni|mercat\w*|quotazion\w*|portafoglio|stocks?|markets?|shares|portfolio|prices)\b/)){if(!NAS.symbols.length||NAS.none)return coin('bitcoin','Bitcoin');return quotes(NAS.symbols)}
 {const x=!NAS.none&&symFind(t);if(x)return quotes([x])}
 if(has(/\b(bitcoin|btc)\b/))return coin('bitcoin','Bitcoin');
 if(has(/\b(ethereum|ether|eth)\b/))return coin('ethereum','Ethereum');
 if(has(/\b(che ore|che ora|ore sono|what time|the time)\b/))return L('Sono le ','It is ')+new Date().toLocaleTimeString(V.vc.lang=='en'?'en-GB':'it-IT',{hour:'2-digit',minute:'2-digit'})+'.';
 if(has(/\b(che giorno|che data|data di oggi|what day|the date|today s date)\b/))return L('Oggi è ','Today is ')+new Date().toLocaleDateString(V.vc.lang=='en'?'en-GB':'it-IT',{weekday:'long',day:'numeric',month:'long',year:'numeric'})+'.';
 if(has(/\b(come stai|how are you)\b/))return L('Sto bene, grazie! ','I am fine, thanks! ')+await stats();
 if(has(/\b(statistic\w*|stats|stato|status)\b/))return stats();
 if(has(/\b(chi sei|come ti chiami|who are you|your name)\b/))return L('Sono Vocalino, la voce del tuo QuasiPC: guardo con questi occhi, ascolto e ti dico le cose.','I am Vocalino, the voice of your QuasiPC: I look with these eyes, listen and tell you things.');
 if(has(/\b(ti voglio bene|sei bravo|bravo|good job|i love you|well done)\b/))return L('Grazie! Anche tu sei bravo.','Thank you! You are nice too.');
 if(has(/\b(aiuto|cosa sai fare|cosa puoi fare|comandi|help|what can you do|commands)\b/))return L('Posso: accendere o fermare la radio (anche "metti radio" e il nome), la prossima, il volume, YouTube o una playlist, il meteo, il Bitcoin e i tuoi titoli ("titoli", o il nome), l\'ora, la data, le statistiche del QuasiPC, il riepilogo della giornata, cercare su Wikipedia ("cerca...", "chi è..."), e i tuoi comandi. "Arrivederci" mi chiude.','I can: start or stop the radio (also "play radio" and its name), next, volume, YouTube or a playlist, the weather, Bitcoin and your stocks ("stocks", or their name), the time, the date, the QuasiPC\'s stats, a briefing of the day, Wikipedia ("search...", "who is..."), and your own commands. "Goodbye" closes me.');
 if(has(/\b(apri|open)\b.*\bmusic\w*/)){setTimeout(()=>qa.openPage('/music'),2500);return L('Apro Musica.','Opening Music.')}
 if(has(/\b(youtube|playlist|video|canzon\w*|song)\b/)){if(!S.yt.length)return L('Non ci sono video salvati: aggiungili nella scheda YouTube.','There are no saved videos: add them in the YouTube tab.');
  const x=findName(t,S.yt,ytName)||S.yt[0];playYt(x);return L('Metto ','Playing ')+ytName(x)+'.'}
 if(has(/\b(radio|accendi|metti|riprendi|play|start|resume|turn on|put on)\b/)){
  const f=findName(t,S.fav,x=>x.name);
  if(f){play(f);return L('Metto ','Playing ')+f.name+'.'}
  if(!has(/\bradio\b/)&&SRC=='yt'&&YI){if(!playing())toggle();return L('Riprendo.','Resuming.')}
  const d=CUR||S.fav.find(x=>x.id==S.def)||S.fav[0];if(!d)return L('Non hai radio preferite: cercane una nella scheda Radio.','You have no favourite radios: find one in the Radio tab.');
  if(SRC=='yt'||!playing())play(d);return L('Ecco ','Here is ')+d.name+'.'}
 if(has(/\b(grazie|thanks|thank you)\b/))return L('Prego!','You\'re welcome!');
 if(has(/\b(ciao|salve|buongiorno|buonasera|hello|hi|hey|good morning|good evening)\b/))return L('Ciao! Dimmi cosa faccio.','Hi! Tell me what to do.');
 if(depth<1&&typeof chatOn=='function'&&chatOn())return chatAnswer(raw.trim());   // not a command: a chat (chat.js)
 return L('Non ho capito: "','I didn\'t get it: "')+raw.trim().slice(0,80)+'". '+L('Prova "aiuto".','Try "help".')}
// what to look up, from the words as said (accents kept): "ok Vocalino, cerca Leonardo da Vinci" -> "Leonardo da Vinci"
const sq=raw=>raw.replace(/[’‘`´]/g,"'").replace(/^.*?\b(cercami|cerca|search for|search|look up|parlami di|tell me about|chi (?:è|e|é|era|erano|sono|fu)|(?:che )?cos(?:'|a |\s)?[èeé]|(?:che )?cosa sono|che cosa (?:è|e)|who(?:'s| is| was| were| are)|what(?:'s| is| was| are))\s+/i,'')
 .replace(/^(su|in|on) (wikipedia|internet|google|rete)\s+/i,'').replace(/^(stato|stata|stati|state)\s+/i,'').trim();
// speaking (the radio goes quieter meanwhile)
function speak(text){if(!V.vc.speak||!window.speechSynthesis||!text)return Promise.resolve();return new Promise(done=>{try{speechSynthesis.cancel();
 const u=new SpeechSynthesisUtterance(text.slice(0,400)),lg=V.vc.lang=='en'?'en':'it';u.lang=lg=='en'?'en-GB':'it-IT';
 const vv=speechSynthesis.getVoices().filter(v=>v.lang.toLowerCase().startsWith(lg));if(vv.length)u.voice=vv.find(v=>/google|natural|premium|enhanced/i.test(v.name))||vv[0];
 const v0=A.volume;A.volume=v0*0.3;const end=()=>{A.volume=$('vol').value/100;done()};u.onend=end;u.onerror=end;setTimeout(end,30000);speechSynthesis.speak(u)}catch(e){done()}})}
async function ask(text,via,heard){if(!text||!text.trim())return'';vlog('me',text,via);face('think','');let a;
 try{a=await handle(text)}catch(e){a=L('Non ci riesco ora: ','I can\'t now: ')+e.message}
 vlog('voc',a,via);face('talk',a);
 const bye=BYE;BYE=false;   // the answer goes back at once (Telegram), the voice goes on meanwhile
 speak(a).then(()=>{face('idle',a);if(bye)setTimeout(()=>qa.openPage('/'),800)});
 return a}
function vlog(who,text,via){VLOG.push({who,text,via,t:new Date()});if(VLOG.length>12)VLOG.shift();
 const ic={mic:'&#127908;',tg:'&#9992;&#65039;',text:'&#9000;&#65039;'};
 $('vlg').innerHTML=VLOG.slice().reverse().map(x=>`<div class="msg ${x.who}"><small>${x.who=='me'?(ic[x.via]||'')+' '+E('Tu','You'):'&#127897;&#65039; Vocalino'} &middot; ${x.t.toLocaleTimeString().slice(0,5)}</small>${esc(x.text)}</div>`).join('')}
// ---- the inputs: typed, recorded here, an audio file
function vsend(){const t=$('vtx').value.trim();if(!t)return;$('vtx').value='';ask(t,'text')}
async function fromAudio(blob,via){try{const t=await transcribe(blob);if(!t)return qa.toast(E('Non ho sentito parole','No words heard'),1),face('idle');$('vtx').value='';return ask(t,via)}
 catch(e){vstat(e.message,1);face('idle');qa.toast(e.message,1)}}
let RECON=false;
async function recBtn(){const b=$('vrec');
 if(!RECON){try{await qa.record('start');RECON=true;b.classList.add('rec');b.innerHTML='&#9632; '+E('Fine','Stop');face('listen','')}catch(e){qa.toast(e.message,1)}return}
 RECON=false;b.classList.remove('rec');b.innerHTML='&#127908; '+E('Parla','Talk');try{const blob=await qa.record('stop');fromAudio(blob,'mic')}catch(e){qa.toast(e.message,1);face('idle')}}
function fileIn(inp){const f=inp.files&&inp.files[0];inp.value='';if(f)fromAudio(f,'mic')}
// ---- the settings
async function vload(){try{V=await qa.get('/vstate');V.vc.cmds=V.vc.cmds||[]}catch(e){}
 try{const n=await qa.get('/nas');NAS=n.none?{none:true,place:{name:''},symbols:[]}:{place:n.place||{name:''},symbols:n.symbols||[]}}catch(e){}
 $('vlang').value=V.vc.lang;$('vmod').value=V.vc.model;$('vsp').checked=V.vc.speak;$('vpl').textContent=V.vc.place.name||(NAS.place.name?NAS.place.name+E('',' (from the Weather app)'):E('nessuno','none'));
 $('vbmic').classList.toggle('hide',!V.mic);vtexts();drawCmds()}
async function vset(o){try{await qa.post('/vset',o);Object.assign(V.vc,o);vtexts()}catch(e){qa.toast(e.message,1)}}
async function placeFind(){const q=$('vpq').value.trim();if(!q)return;try{const j=await(await fetch('https://geocoding-api.open-meteo.com/v1/search?count=5&language='+V.vc.lang+'&name='+encodeURIComponent(q))).json();
 $('vpr').innerHTML=(j.results||[]).map((p,i)=>`<button class="btn" style="background:var(--line);margin:3px" onclick='placeSet(${JSON.stringify({name:p.name,lat:p.latitude,lon:p.longitude}).replace(/'/g,'&#39;')})'>${esc(p.name)}${p.admin1?', '+esc(p.admin1):''} ${esc(p.country_code||'')}</button>`).join('')||'<span class="mut">'+E('Nessun posto trovato','No place found')+'</span>'}catch(e){qa.toast(e.message,1)}}
async function placeSet(p){await vset({place:p});$('vpl').textContent=p.name;$('vpr').innerHTML='';$('vpq').value=''}
function drawCmds(){const c=V.vc.cmds;$('vcl').innerHTML=c.length?c.map((x,i)=>`<div class="st"><div><div class="nm">"${esc(x.when)}"</div><small>${x.say?'&#128172; '+esc(x.say):''}${x.say&&x.run?' &middot; ':''}${x.run?'&#9881;&#65039; '+esc(x.run):''}</small></div><button class="ib" title="Try" onclick="ask(V.vc.cmds[${i}].when,'text')">&#9654;</button><button class="ib" title="Remove" onclick="cmdDel(${i})">&#10005;</button></div>`).join('')
 :`<p class="mut" style="margin:4px">${E('Nessuno ancora. Esempio: quando dico "protocollo colazione", rispondi "Buongiorno!" e fai "radio; meteo; bitcoin".','None yet. Example: when I say "breakfast protocol", answer "Good morning!" and do "radio; weather; bitcoin".')}</p>`}
async function cmdAdd(){try{await qa.post('/vcmd',{when:$('vcw').value,say:$('vcs').value,run:$('vcr').value});['vcw','vcs','vcr'].forEach(i=>$(i).value='');await vload();qa.toast(E('Comando aggiunto','Command added'))}catch(e){qa.toast(e.message,1)}}
async function cmdDel(i){try{await qa.post('/vcmd',{del:i+1});vload()}catch(e){qa.toast(e.message,1)}}
function vtexts(){$('vrec').innerHTML=RECON?'&#9632; '+E('Fine','Stop'):'&#127908; '+E('Parla','Talk');
 const z=$('vmsz');if(z)z.textContent=V.vc.model=='base'?'~77 MB':'~41 MB'}
// ---- Telegram (only the master: the bot's key)
const TGA=(m,q)=>'https://api.telegram.org/bot'+TG.token+'/'+m+(q?'?'+q:'');
async function tgCall(m,body){const r=await fetch(TGA(m),{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body||{})});
 const j=await r.json().catch(()=>({}));if(!j.ok){const e=new Error(j.description||'Telegram '+r.status);e.code=j.error_code||r.status;throw e}return j.result}
const tgSay=(chat,text)=>tgCall('sendMessage',{chat_id:chat,text:String(text).slice(0,4000)}).catch(()=>{});
function tgStat(t,bad){$('tgs').innerHTML=t;$('tgs').className='st2 '+(bad?'bad':'ok')}
async function tgLoad(){try{TG=await qa.post('/tg',{})}catch(e){TG=null}$('tgc').classList.toggle('hide',!TG);$('tgno').classList.toggle('hide',!!TG);if(!TG)return;
 $('tgon').checked=TG.on;$('tgk').value=TG.token?TG.token.replace(/:.*/,':••••••••'):'';drawTg();if(TG.on&&TG.token)tgLoop()}
function drawTg(){$('tgch').innerHTML=TG.chats.length?TG.chats.map(c=>`<div class="st"><div><div class="nm">&#128172; ${esc(c.name||c.id)}</div><small>chat ${esc(c.id)}</small></div><button class="ib" title="Remove" onclick="tgDel('${esc(c.id)}')">&#10005;</button></div>`).join('')
 :`<p class="mut" style="margin:4px">${E('Nessuna chat abbinata: premi "Abbina una chat".','No chat paired: press "Pair a chat".')}</p>`;
 $('tgp').innerHTML=PAIR&&Date.now()-PAIRAT<600000?E('Manda al bot questo numero: ','Send the bot this number: ')+`<b style="font-size:1.3em;letter-spacing:2px">${PAIR}</b> <span class="mut">(10 min)</span>`:''}
async function tgSave(){const k=$('tgk').value.trim();if(k.includes('•'))return qa.toast(E('Incolla la chiave intera del bot','Paste the bot\'s whole key'),1);
 if(!/^\d+:[\w-]{20,}$/.test(k))return qa.toast(E('Non è la chiave di un bot (123456:ABC-...)','That is not a bot\'s key (123456:ABC-...)'),1);
 try{const me=await(await fetch('https://api.telegram.org/bot'+k+'/getMe')).json();if(!me.ok)throw Error(E('Telegram non conosce questa chiave','Telegram doesn\'t know this key'));
  TG=await qa.post('/tg',{token:k,on:true});$('tgon').checked=true;$('tgk').value=k.replace(/:.*/,':••••••••');TG.bot=me.result.username;drawTg();qa.toast('@'+me.result.username+' OK');tgLoop()}catch(e){qa.toast(e.message,1)}}
async function tgOn(on){try{TG=await qa.post('/tg',{on});if(on)tgLoop();else tgStat(E('Spento','Off'))}catch(e){qa.toast(e.message,1)}}
async function tgDel(id){try{TG=await qa.post('/tg',{delchat:id});drawTg()}catch(e){qa.toast(e.message,1)}}
function tgPair(){if(!TG||!TG.token)return qa.toast(E('Prima la chiave del bot','First the bot\'s key'),1);PAIR=String(100000+(rand32()%900000));PAIRAT=Date.now();drawTg()}
function rand32(){const a=new Uint32Array(1);crypto.getRandomValues(a);return a[0]}
async function tgLoop(){if(TGRUN)return;TGRUN=true;const t0=Date.now()/1000;let bot='';
 try{while(TG&&TG.on&&TG.token){
  if(Date.now()-leaseAt>15000){const l=await qa.post('/lease',{id:TGID}).catch(()=>null);
   if(!l||!l.ok){tgStat(E('&#9888;&#65039; Un\'altra pagina di Vocalino parla già con Telegram','&#9888;&#65039; Another Vocalino page already talks with Telegram'),1);await sleep(20000);continue}leaseAt=Date.now()}
  if(!bot){try{bot=(await tgCall('getMe')).username;TG.bot=bot}catch(e){if(e.code==401||e.code==404){tgStat(E('&#10060; La chiave del bot non vale più','&#10060; The bot\'s key is no longer valid'),1);break}await sleep(8000);continue}}
  let u;try{u=await(await fetch(TGA('getUpdates','timeout=25&offset='+TGOFF+'&allowed_updates='+encodeURIComponent('["message"]')))).json()}
  catch(e){tgStat(E('&#9888;&#65039; Telegram non risponde (internet?)','&#9888;&#65039; Telegram doesn\'t answer (internet?)'),1);await sleep(6000);continue}
  if(!u.ok){tgStat('&#9888;&#65039; '+esc(u.error_code==409?E('Il bot è usato da un altro programma (o ha un webhook)','The bot is used by another program (or has a webhook)'):u.description||'Telegram'),1);if(u.error_code==401)break;await sleep(15000);continue}
  tgStat(E('&#9989; In ascolto su Telegram: ','&#9989; Listening on Telegram: ')+'<b>@'+esc(bot)+'</b>'+E(' (tieni aperta questa pagina)',' (keep this page open)'));
  for(const x of u.result){TGOFF=x.update_id+1;if(!x.message)continue;
   const keep=setInterval(()=>qa.post('/lease',{id:TGID}).then(l=>{if(l&&l.ok)leaseAt=Date.now()}).catch(()=>{}),15000);   // a slow answer (the small AI): still the station
   try{await tgMsg(x.message,t0)}catch(e){}finally{clearInterval(keep)}}}}
 finally{TGRUN=false}}
async function tgMsg(m,t0){const id=String(m.chat.id),known=TG.chats.some(c=>c.id==id),txt=(m.text||'').trim();
 if(!known){if(PAIR&&Date.now()-PAIRAT<600000&&txt==PAIR){const f=m.from||{},name=m.chat.title||[f.first_name,f.last_name].filter(Boolean).join(' ')||f.username||'';
   TG=await qa.post('/tg',{addchat:{id,name}});PAIR='';drawTg();qa.toast(E('Chat abbinata: ','Chat paired: ')+name);
   tgSay(id,L('✅ Abbinato a Vocalino! Mandami un vocale o scrivi, ad esempio "accendi la radio", "meteo", "bitcoin", "aiuto".','✅ Paired with Vocalino! Send me a voice note or write, e.g. "play the radio", "weather", "bitcoin", "help".'))}
  return}   // the others: no answer at all
 if(m.date<t0-60)return;   // written while no page was listening: too old to do now
 if(/^\/(start|help)/.test(txt))return tgSay(id,await handle('aiuto'));
 if(txt){const typing=()=>tgCall('sendChatAction',{chat_id:id,action:'typing'}).catch(()=>{});typing();const k=setInterval(typing,5000);   // "typing..." while it thinks
  try{return tgSay(id,await ask(txt,'tg'))}finally{clearInterval(k)}}
 const f=m.voice||m.audio||m.video_note;if(!f)return tgSay(id,L('Mandami un vocale o un testo.','Send me a voice note or a text.'));
 if(f.file_size>8e6)return tgSay(id,L('Troppo lungo: al massimo un minuto.','Too long: a minute at most.'));
 try{tgCall('sendChatAction',{chat_id:id,action:'typing'}).catch(()=>{});
  const fi=await tgCall('getFile',{file_id:f.file_id}),blob=await(await fetch('https://api.telegram.org/file/bot'+TG.token+'/'+fi.file_path)).blob();
  const heard=await transcribe(blob);if(!heard)return tgSay(id,L('Non ho sentito parole.','I heard no words.'));
  const a=await ask(heard,'tg');tgSay(id,'🎙️ "'+heard+'"\n\n'+a)}catch(e){face('idle');tgSay(id,L('Non ci riesco: ','I can\'t: ')+e.message)}}
// ---- go
$('vtx').addEventListener('keydown',e=>{if(e.key=='Enter')vsend()});
qa.ready.then(()=>{$('vrec').classList.toggle('hide',!qa.canRecord);$('vcap').classList.toggle('hide',qa.canRecord);$('vlive').classList.toggle('hide',!qa.canRecord)});
vload().then(()=>{face('talk',L('Ciao! Sono Vocalino.','Hi! I am Vocalino.'));tgLoad();aiLoad()});
if(window.speechSynthesis)speechSynthesis.getVoices();
