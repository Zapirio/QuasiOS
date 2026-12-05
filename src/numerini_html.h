// Phone page of "Numerini" (proc_numerini.h). All the maths happens here.
// Values: {t:'num',n} {t:'cur',n,c (ISO code: 'EUR', 'USD'...)} {t:'pct',n (10 = 10%)} {t:'date',d (days since 1970)}
//         {t:'time',m (minutes)} {t:'dur',m (minutes)} {t:'days',n}
// Rows:   {v, tag, f}  tag may be ''  f = null | {op:'+-*/', a:row, b:row | {t:'num'|'pct',n}} | {op:'sum', l:[rows]}
// A result only uses rows above it, so there are no loops.
// How it is used: type a number (a tag is optional), then tap numbers in the list:
// one or two for + - x /, three or more for a total. The panel shows every result
// before you pick it.
#pragma once

static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Numerini</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
.bar{display:flex;gap:8px;align-items:center}.bar select{flex:1;font-weight:600}
.big{font-size:1.25em;font-weight:600}.inrow{position:relative}.inrow .cnt{position:absolute;right:12px;top:50%;transform:translateY(-50%);font-size:.78em;color:var(--mut);pointer-events:none}
.inrow input{padding-right:58px}.cnt.full{color:var(--red);font-weight:700}
.addrow{display:flex;gap:8px}.addrow .btn{flex:0 0 auto;padding:0 22px;font-size:1.05em}
.pv{min-height:1.4em;font-size:.92em;margin:6px 2px}.pv.ok{color:var(--acc)}.pv.bad{color:var(--red)}
.hint{font-size:.78em;color:var(--red);min-height:1.1em;margin:3px 2px 0}
.tip{font-size:.85em;color:var(--mut);margin:16px 2px 0;display:flex;gap:10px;align-items:center;flex-wrap:wrap}
.lnk{background:none;border:0;color:var(--acc);text-decoration:underline;cursor:pointer;padding:0}
.list{background:var(--card);border-radius:14px;overflow:hidden;margin:8px 0 12px}
.row{display:flex;align-items:center;gap:12px;padding:12px 14px;border-bottom:1px solid var(--line);cursor:pointer;user-select:none;-webkit-user-select:none}.row:last-child{border:0}
.row .nb{flex:0 0 26px;height:26px;border-radius:13px;border:2px solid var(--line);display:flex;align-items:center;justify-content:center;font-size:.8em;font-weight:700}
.row.sel{background:color-mix(in srgb,var(--acc) 14%,var(--card))}.row.sel .nb{background:var(--acc);border-color:var(--acc);color:#000}
.row .tg{flex:1;min-width:0;word-break:break-word}.row .tg small{display:block;color:var(--mut);font-size:.78em}
.row .vl{font:600 1.1em ui-monospace,Menlo,monospace;white-space:nowrap;text-align:right}.row.res .vl{color:var(--acc)}.row .err{color:var(--red)!important}
.empty{padding:26px;text-align:center;color:var(--mut)}
.act{position:fixed;left:0;right:0;bottom:0;z-index:10;background:var(--card);border-top:2px solid var(--acc);border-radius:18px 18px 0 0;padding:12px 14px calc(14px + env(safe-area-inset-bottom));box-shadow:0 -8px 24px #000c}
.act .in{max-width:640px;margin:0 auto}.ah{display:flex;align-items:center;gap:8px}.ah b{flex:1}
.ops{display:grid;grid-auto-flow:column;grid-auto-columns:1fr;gap:8px;margin:10px 0}
.ops button{min-height:60px;border-radius:12px;border:1px solid var(--line);background:var(--bg);cursor:pointer;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:3px;padding:4px 2px;min-width:0}
.ops button b{font-size:1.5em;line-height:1}.ops button small{font-size:.68em;color:var(--mut);max-width:100%;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.ops button.on{background:var(--acc);color:#000;border-color:var(--acc)}.ops button.on small{color:#000}
.saverow{display:flex;gap:8px;margin-top:6px}.saverow .inrow{flex:1}.saverow .btn{flex:0 0 auto;padding:0 22px}
body.acting .wrap{padding-bottom:340px}
.ck{display:flex;gap:10px;align-items:center;padding:9px 2px}.ck input{width:22px;height:22px}.ck span{flex:1}
</style></head>
<body style="--acc:#aaf028"><div class="wrap">
<div class="bar"><select id="sh" onchange="openSheet(this.value)"></select><button class="ib" onclick="newSheet()" title="New sheet">+</button><button class="ib" onclick="sheetMenu()" title="More">&#8943;</button></div>
<div class="card">
 <div class="chips" id="ty" style="margin-bottom:10px"></div>
 <div class="field hide" id="curf" style="margin-top:0">Currency<select id="cur" onchange="CURDEF=localStorage.numCur=this.value;setType('cur')"></select></div>
 <div class="addrow"><input id="val" class="big" autocomplete="off" enterkeyhint="done"><button class="btn pri" id="addb" onclick="addRow()">Add</button></div>
 <div class="pv" id="pv"></div>
 <div class="inrow"><input id="tag" maxlength="20" autocomplete="off" enterkeyhint="done" placeholder="Tag (optional), e.g. rent"><span class="cnt" id="tc">0/20</span></div>
 <div class="hint" id="th"></div></div>
<div class="tip" id="tip"><span>Tap the numbers to calculate: two for + &minus; &times; &divide;, three or more for a total.</span><button class="lnk" onclick="selAll()">Total of all</button></div>
<div class="list" id="list"></div>
<p class="mut" style="font-size:.8em">Saved on the board as a CSV file (value, tag, formula): download it from &#8943;. Results update by themselves when you change a number.</p>
</div>
<div class="act hide" id="act"><div class="in">
 <div class="ah"><b id="an"></b><button class="ib" id="edit" onclick="editSel()">&#9998; Edit</button><button class="ib" onclick="clearSel()" title="Deselect">&#10005;</button></div>
 <div class="ops" id="ops"></div>
 <input id="cn" class="hide" inputmode="decimal" autocomplete="off" placeholder="the other number, e.g. 12 or 10%">
 <div class="pv" id="cp"></div>
 <div class="saverow"><div class="inrow"><input id="ct" maxlength="20" autocomplete="off" enterkeyhint="done" placeholder="Tag (optional)"><span class="cnt" id="cc">0/20</span></div><button class="btn pri" id="calcb" onclick="saveCalc()">Save</button></div>
 <div class="hint" id="ch"></div></div></div>
<script src="/os/app.js?1"></script><script>
// ---------- tags: what is allowed ----------
const MAXT=20,TAGOK=/^[\p{L}\p{N}][\p{L}\p{N} ._'-]*$/u,TAGBAD=/[^\p{L}\p{N} ._'-]/gu,TAGBAD1=/[^\p{L}\p{N} ._'-]/u;
const tlen=s=>[...s].length;
// ---------- values ----------
const r2=x=>Math.round(x*100)/100,r6=x=>Math.round(x*1e6)/1e6;
// currencies: [ISO code, what can be typed for it, name]. Shown the same way on every phone: symbol first, "." for decimals ($5.00).
const CURS=[['EUR',['€','euro','eur'],'Euro'],['USD',['US$','$','usd','dollar'],'US dollar'],['GBP',['£','gbp','pound'],'British pound'],
 ['JPY',['JP¥','¥','jpy','yen'],'Japanese yen'],['CHF',['chf','fr.'],'Swiss franc'],['CNY',['CN¥','cny','yuan','rmb'],'Chinese yuan'],
 ['INR',['₹','inr','rupee'],'Indian rupee'],['KRW',['₩','krw','won'],'South Korean won'],['BRL',['R$','brl','real'],'Brazilian real'],
 ['CAD',['CA$','cad'],'Canadian dollar'],['AUD',['A$','aud'],'Australian dollar'],['MXN',['MX$','mxn'],'Mexican peso'],
 ['TRY',['₺','try','lira'],'Turkish lira'],['PLN',['zł','pln','zloty'],'Polish złoty'],['SEK',['sek','kr'],'Swedish krona']];
const CURCODES=CURS.map(c=>c[0]),SYM2CODE={'€':'EUR','$':'USD','£':'GBP','¥':'JPY'};
// every way to write a currency, longest first (CA$ before $), with the code it means
const CURTOK=CURS.flatMap(c=>c[1].map(t=>[t,c[0]])).sort((a,b)=>b[0].length-a[0].length);
const reEsc=t=>t.replace(/[.*+?^${}()|[\]\\]/g,'\\$&'),CURRE=new RegExp(CURTOK.map(([t])=>(/^[a-z]/i.test(t)?'\\b':'')+reEsc(t)+(/[a-z]$/i.test(t)?'\\b':'')).join('|'),'i');
let CURDEF=CURCODES.includes(localStorage.numCur)?localStorage.numCur:'EUR';
const curSym=c=>{try{return NF({style:'currency',currency:c,currencyDisplay:'narrowSymbol'}).formatToParts(0).find(p=>p.type=='currency').value}catch(e){return c}};
function pnum(s){s=String(s).replace(/[\s  ']/g,'');const neg=/^-/.test(s);s=s.replace(/^[+-]/,'');
 if(!/^[\d.,]+$/.test(s)||!/\d/.test(s))return NaN;
 // the decimal point is the last , or . ; any other separator must split the thousands in groups of 3
 const nc=(s.match(/,/g)||[]).length,nd=(s.match(/\./g)||[]).length,grp=(x,ch)=>x.indexOf(ch)<0?/^\d*$/.test(x):new RegExp('^\\d{1,3}(\\'+ch+'\\d{3})+$').test(x);
 let ip=s,fp='';
 if(nc&&nd){const dc=s.lastIndexOf(',')>s.lastIndexOf('.')?',':'.',k=s.lastIndexOf(dc);if(s.split(dc).length>2)return NaN;ip=s.slice(0,k);fp=s.slice(k+1);if(!grp(ip,dc==','?'.':','))return NaN}
 else if(nc||nd){const ch=nc?',':'.';if(nc+nd>1||(ch=='.'&&/^\d{1,3}\.\d{3}$/.test(s))){if(!grp(s,ch))return NaN}else{const k=s.indexOf(ch);ip=s.slice(0,k);fp=s.slice(k+1)}}
 ip=ip.replace(/[.,]/g,'');if(fp&&!/^\d+$/.test(fp)||!ip&&!fp)return NaN;
 const n=parseFloat((ip||'0')+'.'+(fp||'0'));return isFinite(n)&&Math.abs(n)<1e13?(neg?-n:n):NaN}
function mkDate(y,m,d){const t=Date.UTC(y,m-1,d),x=new Date(t);return y>=1900&&y<=2200&&x.getUTCMonth()==m-1&&x.getUTCDate()==d?{t:'date',d:Math.round(t/864e5)}:null}
// what the user typed (t = the chosen type, or 'auto')
function parseVal(s,t){s=String(s).trim();if(!s||s.length>40)return null;let m;
 if(t=='auto'||t=='date'){if(m=s.match(/^(\d{4})-(\d{1,2})-(\d{1,2})$/))return mkDate(+m[1],+m[2],+m[3]);
  if(m=s.match(/^(\d{1,2})[\/.-](\d{1,2})[\/.-](\d{2}|\d{4})$/))return mkDate(m[3].length==2?2000+ +m[3]:+m[3],+m[2],+m[1]);if(t=='date')return null}
 if(m=s.match(/^(-?)(\d{1,4})[:.](\d{2})\s*(h|ore|hours?)$/i))return +m[3]<60?{t:'dur',m:(m[1]?-1:1)*(+m[2]*60+ +m[3])}:null;
 if(t=='auto'||t=='time'){if((m=s.match(/^(\d{1,2})[:.](\d{2})$/))&&(t=='time'||s.includes(':'))){const h=+m[1],mi=+m[2];if(h<24&&mi<60)return{t:'time',m:h*60+mi}}
  if(m=s.match(/^(\d{1,4}):(\d{2})$/))return +m[2]<60?{t:'dur',m:+m[1]*60+ +m[2]}:null;if(t=='time')return null}
 if(m=s.match(/^(-?[\d.,]+)\s*(days?|giorni|gg)$/i)){const n=pnum(m[1]);return Number.isInteger(n)?{t:'days',n}:null}
 if(t=='pct'||/%$/.test(s)){const n=pnum(s.replace(/%$/,''));return isNaN(n)?null:{t:'pct',n:r6(n)}}
 const cm=s.match(CURRE);
 if(t=='cur'||cm){const c=cm?CURTOK.find(([k])=>k.toLowerCase()==cm[0].toLowerCase())[1]:CURDEF;
  const n=pnum(s.replace(CURRE,''));return isNaN(n)?null:{t:'cur',n:r2(n),c}}
 const n=pnum(s);return isNaN(n)?null:{t:'num',n:r6(n)}}
// the CSV form: exact, dot as decimal point (written by canon, read by parseCanon)
const two=v=>String(v).padStart(2,'0'),trim0=x=>String(r6(x));
function canon(v){if(!v)return'error';switch(v.t){case'num':return trim0(v.n);case'cur':return v.n.toFixed(2)+' '+v.c;case'pct':return trim0(v.n)+'%';
 case'date':{const x=new Date(v.d*864e5);return x.getUTCFullYear()+'-'+two(x.getUTCMonth()+1)+'-'+two(x.getUTCDate())}
 case'time':return two(Math.floor(v.m/60))+':'+two(v.m%60);case'dur':{const a=Math.abs(v.m);return(v.m<0?'-':'')+Math.floor(a/60)+':'+two(a%60)+' h'}case'days':return v.n+' days'}}
function parseCanon(s){let m;
 if(m=s.match(/^-?\d+(\.\d+)?$/))return{t:'num',n:+s};if(m=s.match(/^(-?\d+\.\d\d) ([A-Z]{3}|[€$£¥])$/)){const c=SYM2CODE[m[2]]||m[2];return CURCODES.includes(c)?{t:'cur',n:+m[1],c}:null}
 if(m=s.match(/^(-?\d+(\.\d+)?)%$/))return{t:'pct',n:+m[1]};if(m=s.match(/^(\d{4})-(\d\d)-(\d\d)$/))return mkDate(+m[1],+m[2],+m[3]);
 if(m=s.match(/^(\d\d):(\d\d)$/))return +m[1]<24&&+m[2]<60?{t:'time',m:+m[1]*60+ +m[2]}:null;
 if(m=s.match(/^(-?)(\d+):(\d\d) h$/))return{t:'dur',m:(m[1]?-1:1)*(+m[2]*60+ +m[3])};if(m=s.match(/^(-?\d+) days$/))return{t:'days',n:+m[1]};return null}
// on screen, the phone's way
const NF=(o)=>new Intl.NumberFormat('en-US',o);   // 1,250.50 on every phone
function fmt(v){if(!v)return'error';switch(v.t){case'num':return NF({maximumFractionDigits:6}).format(v.n);
 case'cur':return NF({style:'currency',currency:v.c||'EUR'}).format(v.n);case'pct':return NF({style:'percent',maximumFractionDigits:4}).format(v.n/100);
 case'date':return new Date(v.d*864e5).toLocaleDateString('en-GB',{timeZone:'UTC',day:'2-digit',month:'2-digit',year:'numeric'});
 case'time':return canon(v);case'dur':return canon(v);case'days':return v.n+(Math.abs(v.n)==1?' day':' days')}}
const TN={num:'number',cur:'currency',pct:'percentage',date:'date',time:'time',dur:'hours and minutes',days:'days'};
// ---------- the maths ----------
const OPS={'+':'+','-':'−','*':'×','/':'÷'};
function calc(op,A,B){const v=calc1(op,A,B);if((v.n!=null&&!(Math.abs(v.n)<1e13))||(v.m!=null&&!(Math.abs(v.m)<1e9))||(v.d!=null&&!mkDateD(v.d)))throw'the result is too big';return v}
const mkDateD=d=>{const x=new Date(d*864e5);return x.getUTCFullYear()>=1900&&x.getUTCFullYear()<=2200};
function calc1(op,A,B){if(!A||!B)throw'uses a result with an error';
 const a=A.t,b=B.t,num=n=>({t:'num',n:r6(n)}),cur=(n,c)=>({t:'cur',n:r2(n),c}),k=a+'|'+b;
 if(op=='/'&&((b=='num'||b=='days')&&B.n==0||b=='pct'&&B.n==0||b=='cur'&&B.n==0||b=='dur'&&B.m==0))throw"can't divide by zero";
 const same=a==b;
 if(op=='+'||op=='-'){const s=op=='+'?1:-1;
  if(same&&(a=='num'||a=='pct'||a=='days'))return{t:a,n:r6(A.n+s*B.n)};
  if(k=='cur|cur'){if(A.c!=B.c)throw"different currencies";return cur(A.n+s*B.n,A.c)}
  if(k=='cur|num')return cur(A.n+s*B.n,A.c);if(k=='num|cur'&&s>0)return cur(A.n+B.n,B.c);
  if(k=='cur|pct')return cur(A.n*(1+s*B.n/100),A.c);if(k=='num|pct')return num(A.n*(1+s*B.n/100));
  if(a=='date'&&(b=='days'||b=='num')&&Number.isInteger(B.n))return{t:'date',d:A.d+s*B.n};
  if(k=='date|date'&&s<0)return{t:'days',n:A.d-B.d};
  if(k=='time|time'&&s<0)return{t:'dur',m:((A.m-B.m)%1440+1440)%1440};
  if(k=='time|dur')return{t:'time',m:((A.m+s*B.m)%1440+1440)%1440};
  if(k=='dur|dur')return{t:'dur',m:A.m+s*B.m};
  throw"can't "+(s>0?'add':'subtract')+' '+TN[b]+(s>0?' to ':' from ')+TN[a]}
 if(op=='*'){if(b=='cur'&&a!='cur')return calc('*',B,A);if(b=='dur'&&a=='num')return calc('*',B,A);
  if(k=='num|num')return num(A.n*B.n);if(k=='cur|num')return cur(A.n*B.n,A.c);if(k=='cur|pct')return cur(A.n*B.n/100,A.c);
  if(k=='num|pct'||k=='pct|num')return k=='num|pct'?num(A.n*B.n/100):{t:'pct',n:r6(A.n*B.n)};if(k=='pct|pct')return{t:'pct',n:r6(A.n*B.n/100)};
  if(k=='dur|num')return{t:'dur',m:Math.round(A.m*B.n)};if(k=='days|num')return{t:'days',n:Math.round(A.n*B.n)};
  throw"can't multiply "+TN[a]+' by '+TN[b]}
 if(k=='num|num')return num(A.n/B.n);if(k=='cur|num')return cur(A.n/B.n,A.c);if(k=='cur|cur'){if(A.c!=B.c)throw"different currencies";return num(A.n/B.n)}
 if(k=='cur|pct')return cur(A.n/(B.n/100),A.c);if(k=='num|pct')return num(A.n/(B.n/100));if(k=='pct|num')return{t:'pct',n:r6(A.n/B.n)};
 if(k=='dur|num')return{t:'dur',m:Math.round(A.m/B.n)};if(k=='dur|dur')return num(A.m/B.m);if(k=='days|num')return num(A.n/B.n);
 throw"can't divide "+TN[a]+' by '+TN[b]}
const explain=(op,A,B)=>op=='+'&&B.t=='pct'&&A.t!='pct'?' (adds '+fmt(B)+')':op=='-'&&B.t=='pct'&&A.t!='pct'?' (takes off '+fmt(B)+')':'';
// ---------- the sheet ----------
let SHEETS=[],CUR='',R=[],TYPE='auto',SEL=[],OP=null;
function evalRow(i){const r=R[i];if(!r.f)return;r.err='';
 try{if(r.f.op=='sum'){let s=null;for(const j of r.f.l){const v=R[j].v;if(!v)throw'uses a result with an error';s=s?calc('+',s,v):v}r.v=s}
  else{const A=R[r.f.a].v,B=typeof r.f.b=='number'?R[r.f.b].v:r.f.b;if(!A||!B)throw'uses a result with an error';r.v=calc(r.f.op,A,B)}}catch(e){r.v=null;r.err=String(e)}}
function recompute(){R.forEach((_,i)=>evalRow(i))}
const lab=i=>R[i].tag||'#'+(i+1);                        // what the user reads
const ref=i=>R[i].tag?'['+R[i].tag+']':'#'+(i+1);        // what the CSV says
function formula(r){if(!r.f)return'';if(r.f.op=='sum')return'sum '+r.f.l.map(ref).join(' ');return ref(r.f.a)+' '+r.f.op+' '+(typeof r.f.b=='number'?ref(r.f.b):canon(r.f.b))}
const human=r=>!r.f?'':r.f.op=='sum'?'total of '+r.f.l.map(lab).join(', '):lab(r.f.a)+' '+OPS[r.f.op]+' '+(typeof r.f.b=='number'?lab(r.f.b):fmt(r.f.b));
function toCsv(){return'Value,Tag,Formula\n'+R.map(r=>canon(r.v)+','+r.tag+','+formula(r)).join('\n')+'\n'}
// reading a CSV: every field is checked; lines that don't pass are left out (and the user is told)
// one CSV line into fields: quotes respected ("" = a quote); ";" (Excel in Italian) or ","
function splitCsv(line){let q=false,semi=false;for(const ch of line){if(ch=='"')q=!q;else if(!q&&ch==';')semi=true}
 const sep=semi?';':',',out=[];let cur='';q=false;
 for(let i=0;i<line.length;i++){const ch=line[i];if(q){if(ch=='"'){if(line[i+1]=='"'){cur+='"';i++}else q=false}else cur+=ch}
  else if(ch=='"')q=true;else if(ch==sep){out.push(cur.trim());cur=''}else cur+=ch}
 out.push(cur.trim());while(out.length>1&&out[out.length-1]==='')out.pop();return out}
const REF='(\\[[^\\[\\]]{1,20}\\]|#\\d{1,3})',FBIN=new RegExp('^'+REF+' ([+\\-*/]) (?:'+REF+'|(-?\\d+(?:\\.\\d+)?%?))$'),FSUM=new RegExp('^sum( '+REF+')+$'),FREF=new RegExp(REF,'g');
function fromCsv(txt){const out=[],idx={},ln={};let bad=0,n=0;
 for(let line of String(txt).split(/\r?\n/).slice(0,400)){if(!line.trim()||/^﻿?value[,;]/i.test(line))continue;n++;
  const f=splitCsv(line);
  if(f.length>3||out.length>=300){bad++;continue}
  const tag=(f[1]||'').normalize('NFC');if(tag&&(!TAGOK.test(tag)||tlen(tag)>MAXT||idx[tag.toLowerCase()]!=null)){bad++;continue}
  let fo=null,fs=f[2]||'',m;
  if(fs){const t2i=t=>{const j=t[0]=='#'?ln[+t.slice(1)]:idx[t.slice(1,-1).toLowerCase()];return j==null?NaN:j};
   if(m=fs.match(FBIN)){const a=t2i(m[1]),b=m[3]!=null?t2i(m[3]):parseCanon(m[4]);if(!isNaN(a)&&b!=null&&(typeof b!='number'||!isNaN(b)))fo={op:m[2],a,b}}
   else if(FSUM.test(fs)){const l=[...fs.matchAll(FREF)].map(x=>t2i(x[1]));if(!l.some(isNaN))fo={op:'sum',l}}
   if(!fo)bad++}
  const v=parseCanon(f[0])||parseVal(f[0],'auto');if(!v&&!fo){bad++;continue}
  if(tag)idx[tag.toLowerCase()]=out.length;ln[n]=out.length;out.push({v,tag,f:fo})}
 return{rows:out,bad}}
// ---------- board ----------
// the board's screen font has $ £ ¥ but not € ₹ ₩...: there the code goes first (EUR 700.00)
const lcdFmt=v=>v&&v.t=='cur'?({USD:'$',GBP:'£',JPY:'¥'}[v.c]?fmt(v).replace(/^-?\D+/,x=>x.replace(/[^-]+/,{USD:'$',GBP:'£',JPY:'¥'}[v.c])):v.c+' '+NF({minimumFractionDigits:2,maximumFractionDigits:2}).format(v.n)):fmt(v);
const lastShow=()=>{const l=R[R.length-1];return`&lv=${enc(l?lcdFmt(l.v):'')}&lt=${enc(l?l.tag||(l.f?human(l):''):'')}`};
async function save(){
 const r=await fetch(`/api/num/save?s=${enc(CUR)}${lastShow()}`,{method:'POST',headers:{'Content-Type':'text/plain'},body:toCsv()}).catch(()=>null);
 if(!r)return toast('Board not reachable: not saved',1);if(!r.ok)toast(r.status==401||r.status==403?'Log in to save':await r.text(),1)}
async function sheets(){try{SHEETS=await getj('/api/num/list')}catch(e){SHEETS=[]}
 $('sh').innerHTML=SHEETS.length?SHEETS.map(n=>`<option${n==CUR?' selected':''}>${esc(n)}</option>`).join(''):'<option value="">No sheets yet</option>'}
async function openSheet(n){SEL=[];OP=null;if(!n){CUR='';R=[];return draw()}
 const r=await fetch('/api/num/get?s='+enc(n),{cache:'no-store'});if(!r.ok)return toast(await r.text(),1);
 const p=fromCsv(await r.text());CUR=n;R=p.rows;recompute();localStorage.numSheet=n;draw();
 if(p.bad)toast(p.bad+' line'+(p.bad>1?'s':'')+' of this file could not be read and were left out',1);
 post(`/api/num/show?s=${enc(n)}&n=${R.length}${lastShow()}`,1)}
async function newSheet(){const v=await dlg('New sheet','<div class="field">Name<input id="n" maxlength="32" placeholder="e.g. House"></div><p class="mut" style="font-size:.82em">Letters, numbers, spaces, - and _</p>','Create');
 if(!v)return;const n=v.n.trim();if(!/^[A-Za-z0-9À-ɏ][A-Za-z0-9À-ɏ _-]{0,31}$/.test(n))return toast('Use letters, numbers, spaces, - and _',1);
 if(SHEETS.includes(n))return openSheet(n);CUR=n;R=[];await save();await sheets();openSheet(n)}
async function sheetMenu(){if(!CUR)return toast('Create a sheet first with +');const v=await dlg(CUR,`<div class="field">What to do<select id="a"><option value="dl">Download the CSV file</option><option value="ren">Rename the sheet</option><option value="del">Delete the sheet</option></select></div>
 <div class="field">New name (for rename)<input id="n" maxlength="32" value="${esc(CUR)}"></div>`,'Do it');if(!v)return;
 if(v.a=='dl'){location.href='/api/num/get?dl=1&s='+enc(CUR);return}
 if(v.a=='ren'){if(await post('/api/num/ren?s='+enc(CUR)+'&to='+enc(v.n.trim()))!=null){CUR=v.n.trim();localStorage.numSheet=CUR;sheets()}return}
 if(await dlg('Delete "'+CUR+'"?','<p class="mut">The sheet and its CSV file are deleted.</p>','Delete')&&await post('/api/num/del?s='+enc(CUR))!=null){CUR='';R=[];await sheets();draw()}}
// ---------- adding a number ----------
const TYPES=[['auto','Auto'],['num','123'],['cur','Money'],['pct','%'],['date','Date'],['time','Time']];
$('cur').innerHTML=CURS.map(c=>`<option value="${c[0]}">${esc(curSym(c[0]))}  ${c[2]} (${c[0]})</option>`).join('');$('cur').value=CURDEF;
$('ty').innerHTML=TYPES.map(t=>`<button data-t="${t[0]}" onclick="setType('${t[0]}')">${t[1]}</button>`).join('');
function setType(t){TYPE=t;document.querySelectorAll('#ty button').forEach(b=>b.classList.toggle('on',b.dataset.t==t));const i=$('val');
 i.type=t=='date'?'date':t=='time'?'time':'text';i.inputMode=t=='num'||t=='cur'||t=='pct'?'decimal':'text';
 $('curf').classList.toggle('hide',t!='cur');
 i.placeholder=t=='cur'?'e.g. 700 ('+curSym(CURDEF)+')':t=='pct'?'e.g. 10':t=='num'?'e.g. 12.5':curSym(CURDEF)+'700  ·  10%  ·  26/11/2026  ·  8:30';valPrev()}
const curVal=()=>parseVal($('val').value,TYPE);
function valPrev(){const s=$('val').value.trim(),v=curVal(),p=$('pv');p.className='pv '+(s?v?'ok':'bad':'');
 p.textContent=!s?'':v?'= '+fmt(v)+'  · '+TN[v.t]:"I don't understand this number";chkAdd()}
// a tag: optional; counter always visible, wrong characters taken out as you type
function tagInput(inp,cnt,hint,check){inp.addEventListener('input',()=>{let s=inp.value.normalize('NFC'),h='';
 if(TAGBAD1.test(s)){s=s.replace(TAGBAD,'');h="Only letters, numbers, spaces and . _ ' -"}
 if([...s].length>MAXT)s=[...s].slice(0,MAXT).join('');if(s!==inp.value)inp.value=s;
 const n=tlen(s);cnt.textContent=n+'/'+MAXT;cnt.classList.toggle('full',n>=MAXT);
 if(!h)h=tagErr(s);if(!h&&n>=MAXT)h='That is the maximum: '+MAXT+' characters';
 hint.textContent=h;check()})}
function tagErr(s){s=s.trim();return!s?'':!TAGOK.test(s)?'Start with a letter or a number':tlen(s)>MAXT?'Max '+MAXT+' characters':R.some(r=>r.tag.toLowerCase()==s.toLowerCase())?'Already used in this sheet':''}
const clearTag=(i,c,h)=>{$(i).value='';$(c).textContent='0/'+MAXT;$(c).classList.remove('full');$(h).textContent=''};
function chkAdd(){$('addb').disabled=!curVal()||!!tagErr($('tag').value)}
tagInput($('tag'),$('tc'),$('th'),chkAdd);tagInput($('ct'),$('cc'),$('ch'),act);
$('val').oninput=valPrev;$('val').onkeydown=e=>{if(e.key=='Enter')addRow()};$('tag').onkeydown=e=>{if(e.key=='Enter')addRow()};
async function addRow(){const v=curVal(),t=$('tag').value.normalize('NFC').trim(),e=tagErr(t);if(!v)return toast($('val').value.trim()?"I don't understand this number":'Type a number first',1);if(e)return toast(e,1);
 if(R.length>=300)return toast('A sheet holds up to 300 numbers',1);if(!CUR){CUR='My numbers';await save();await sheets()}
 R.push({v,tag:t,f:null});$('val').value='';clearTag('tag','tc','th');valPrev();draw();save();$('val').focus()}
// ---------- the list: tap to select ----------
function draw(){
 $('list').innerHTML=R.length?R.map((r,i)=>{const k=SEL.indexOf(i);return`<div class="row${r.f?' res':''}${k>=0?' sel':''}" onclick="tap(${i})"><span class="nb">${k>=0?k+1:''}</span><div class="tg">${r.tag?esc(r.tag):'<span class="mut">#'+(i+1)+'</span>'}${r.f?'<small>ƒ '+esc(human(r))+'</small>':''}${r.err?'<small class="err">'+esc(r.err)+' &middot; tap to fix</small>':''}</div><div class="vl">${esc(fmt(r.v))}</div></div>`}).join(''):
  `<div class="empty">${CUR?'No numbers yet: add the first one above':'Type a number above: a sheet is made for you'}</div>`;
 $('tip').classList.toggle('hide',!R.length||!!SEL.length);act()}
function tap(i){if(!R[i].v)return rowDlg(i);const k=SEL.indexOf(i);if(k>=0)SEL.splice(k,1);else SEL.push(i);
 if(SEL.length>=3)OP='sum';else if(OP=='sum')OP=null;draw();if(SEL.length==1&&!OP)$('cn').value=''}
function clearSel(){SEL=[];OP=null;$('cn').value='';draw()}
function selAll(){SEL=R.map((r,i)=>i).filter(i=>R[i].v&&!R[i].f);if(SEL.length<2){SEL=[];return toast('Add at least two numbers first')}OP=SEL.length>=3?'sum':'+';draw()}
function editSel(){const i=SEL[0];clearSel();rowDlg(i)}
// the other number when only one line is selected: a plain number or a percentage
function typedB(){const v=parseVal($('cn').value,'auto');return v&&(v.t=='num'||v.t=='pct')?v:null}
function calcWith(op){const n=SEL.length,A=R[SEL[0]].v;
 if(op=='sum'){let s=null;for(const j of SEL)s=s?calc('+',s,R[j].v):R[j].v;return{v:s,f:{op:'sum',l:[...SEL]},txt:SEL.map(lab).join(' + ')}}
 const B=n==1?typedB():R[SEL[1]].v;if(!B)throw n==1&&$('cn').value.trim()?'Type a number (or a %)':'Type the other number';
 return{v:calc(op,A,B),f:{op,a:SEL[0],b:n==1?B:SEL[1]},txt:lab(SEL[0])+' '+OPS[op]+' '+(n==1?fmt(B):lab(SEL[1])),A,B}}
function calcSel(){if(!OP)return{e:SEL.length==1?'Pick + − × ÷, or tap another number':'Pick + − × ÷'};try{return calcWith(OP)}catch(e){return{e:String(e)}}}
function act(){const n=SEL.length;$('act').classList.toggle('hide',!n);document.body.classList.toggle('acting',!!n);if(!n)return;
 $('an').textContent=n==1?lab(SEL[0])+' = '+fmt(R[SEL[0]].v):n+' numbers selected';$('edit').classList.toggle('hide',n!=1);
 const ops=n>=3?['sum']:['+','-','*','/'];
 $('ops').innerHTML=ops.map(o=>{let res='';if(n>1||typedB())try{res=fmt(calcWith(o).v)}catch(e){res='—'}
  return`<button data-o="${o}" class="${OP==o?'on':''}"><b>${o=='sum'?'&Sigma; Total':OPS[o]}</b><small>${esc(res)}</small></button>`}).join('')+(n==2?'<button data-o="swap" title="Swap the two"><b>&#8644;</b><small>swap</small></button>':'');
 $('cn').classList.toggle('hide',!(n==1&&OP));
 const c=calcSel(),p=$('cp');p.className='pv '+(c.v?'ok':'bad');p.textContent=c.v?c.txt+' = '+fmt(c.v)+(c.A?explain(OP,c.A,c.B):''):c.e;
 $('calcb').disabled=!c.v||!!tagErr($('ct').value)}
$('ops').onclick=e=>{const b=e.target.closest('button');if(!b)return;const o=b.dataset.o;
 if(o=='swap')SEL.reverse();else OP=o;draw();if(SEL.length==1&&o!='swap')$('cn').focus()};
$('cn').oninput=act;$('cn').onkeydown=e=>{if(e.key=='Enter')$('ct').focus()};$('ct').onkeydown=e=>{if(e.key=='Enter')saveCalc()};
async function saveCalc(){const c=calcSel(),t=$('ct').value.normalize('NFC').trim(),e=tagErr(t);if(!c.v)return toast(c.e,1);if(e)return toast(e,1);
 if(R.length>=300)return toast('A sheet holds up to 300 numbers',1);
 R.push({v:c.v,tag:t,f:c.f});SEL=[];OP=null;$('cn').value='';clearTag('ct','cc','ch');draw();save();toast((t||'#'+R.length)+' = '+fmt(c.v));
 const l=$('list').lastElementChild;if(l)l.scrollIntoView({behavior:'smooth',block:'center'})}
// ---------- one line: change or delete ----------
const users=i=>R.map((r,j)=>[r,j]).filter(([r])=>r.f&&(r.f.op=='sum'?r.f.l.includes(i):r.f.a==i||r.f.b===i)).map(a=>a[1]);
async function rowDlg(i){const r=R[i];
 const v=await dlg(lab(i),`<div class="mut" style="margin-bottom:8px">${esc(fmt(r.v))}${r.f?' &middot; '+esc(human(r)):' &middot; '+TN[r.v.t]}${r.err?'<br><span style="color:var(--red)">'+esc(r.err)+'</span>':''}</div>`+
  (r.f?'':`<div class="field">Value<input id="v" value="${esc(r.v.t=='cur'||r.v.t=='pct'?fmt(r.v):canon(r.v))}"></div>`)+
  `<div class="field">Tag (optional, max ${MAXT})<input id="t" maxlength="20" value="${esc(r.tag)}"></div><label class="ck"><input type="checkbox" id="d"><span>Delete it</span></label>`,'Save');
 if(!v)return;
 if(v.d){let gone=new Set([i]),more=true;while(more){more=false;R.forEach((x,j)=>{if(!gone.has(j)&&x.f&&(x.f.op=='sum'?x.f.l.some(k=>gone.has(k)):gone.has(x.f.a)||gone.has(x.f.b)))gone.add(j),more=true})}
  if(gone.size>1&&!await dlg('Delete '+gone.size+' lines?','<p class="mut">These results use it and go too: '+esc([...gone].filter(j=>j!=i).map(lab).join(', '))+'</p>','Delete'))return;
  const keep=R.map((x,j)=>j).filter(j=>!gone.has(j)),map={};keep.forEach((j,k)=>map[j]=k);
  R=keep.map(j=>{const x=R[j];if(x.f){if(x.f.op=='sum')x.f.l=x.f.l.map(k=>map[k]);else{x.f.a=map[x.f.a];if(typeof x.f.b=='number')x.f.b=map[x.f.b]}}return x});
  SEL=[];OP=null;recompute();draw();save();return}
 const t=(v.t||'').normalize('NFC').trim();if(t.toLowerCase()!=r.tag.toLowerCase()){const e=tagErr(t);if(e)return toast(e,1)}else if(t&&(!TAGOK.test(t)||tlen(t)>MAXT))return toast('Bad tag',1);
 if(!r.f){const nv=parseCanon(v.v.trim())||parseVal(v.v,'auto')||parseVal(v.v,r.v.t);if(!nv)return toast("I don't understand this number",1);r.v=nv}
 r.tag=t;recompute();draw();save();const u=users(i);if(u.length&&!r.f)toast('Updated: '+u.map(lab).join(', '))}
window.onLogin=async()=>{await sheets();openSheet(localStorage.numSheet&&SHEETS.includes(localStorage.numSheet)?localStorage.numSheet:SHEETS[0]||'')};
setType('auto');shell('Numerini').then(window.onLogin);
</script></body></html>)HTML";
#include "gz/numerini_html.h"   // the same pages, gzip-compressed (tools/gzpages.py)
