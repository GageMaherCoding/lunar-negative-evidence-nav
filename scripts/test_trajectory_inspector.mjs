// Traverse all recorded sequence frames in a mock DOM; no browser rendering claim.
import fs from "node:fs";
import vm from "node:vm";
import assert from "node:assert/strict";
const html=fs.readFileSync(process.argv[2],"utf8");
const script=html.split("<script>")[1].split("</script>")[0];
const canvas=new Proxy({}, {get:(_,key)=>(...args)=>{
  if(["translate","rotate","arc","strokeRect","lineTo","moveTo"].includes(key))
    assert(args.every(Number.isFinite),"Nonfinite drawing coordinates "+key);
},set:()=>true});
class Element{
  constructor(){this.children=[];this.value="";this.dataset={};this.attributes={};this.textContent="";}
  append(...children){this.children.push(...children);if(!this.value&&children[0]?.value)this.value=children[0].value;}
  replaceChildren(){this.children=[];}
  addEventListener(){}
  getContext(){return canvas;}
  setAttribute(k,v){this.attributes[k]=v;}
  getAttribute(k){return this.attributes[k];}
  set src(v){this.setAttribute("src",v);assert(v.startsWith("data:image/png;base64,"));}
}
const elements=new Map();
const document={getElementById:id=>{if(!elements.has(id))elements.set(id,new Element());return elements.get(id);},createElement:()=>new Element()};
document.getElementById("method").value="track_base";document.getElementById("step").value="0";
const ctx=vm.createContext({document,console});
vm.runInContext(script,ctx);
const tested=vm.runInContext(`(()=>{let n=0;
  for(const [key,s] of Object.entries(DATA.sequences))for(const method of ["track_base","track_absence"])for(let step=0;step<9;step++){
    $("sequence").value=key;$("method").value=method;$("step").value=step;render();
    const row=s.frames[step].methods[method];
    if($("camera").hidden!==(step===4))throw Error("Incorrect camera blackout");
    if($("stepLabel").textContent!==(step+1)+" / 9")throw Error("Incorrect frame label");
    if($("timeline").children.length!==9)throw Error("Incorrect timeline length");
    if($("timeline").children[step].dataset.source!==row.source)throw Error("Incorrect timeline source");
    if($("error").textContent!==(row.center_error_px===""?"—":Number(row.center_error_px).toFixed(2)))throw Error("Incorrect center error");
    if(row.source==="unavailable"&&$("status").textContent!=="No location emitted")throw Error("Incorrect abstention status");
    n++;
  }return n;
})()`,ctx);
assert.equal(tested,180);console.log("Sequence inspector frame checks:",tested);
