// Software smoke test: traverse every recorded case using a mock DOM/canvas.
// This does not substitute for a browser rendering or accessibility audit.
import fs from "node:fs";
import vm from "node:vm";
import assert from "node:assert/strict";
const html=fs.readFileSync(process.argv[2],"utf8");
const script=html.split("<script>")[1].split("</script>")[0];
const transforms=[];
const context2d=new Proxy({}, {get:(_,key)=> (...args)=>{
    if(["translate","rotate","scale","arc","strokeRect"].includes(key))
        assert(args.every(Number.isFinite),"Nonfinite canvas coordinates: "+key);
    if(key==="translate")transforms.push(args);
},set:()=>true});
class Element {
    constructor(){this.children=[];this.value="";this.textContent="";this.checked=true;this.style={};}
    set value(v){this.selected=String(v);}
    get value(){return this.selected;}
    append(...items){this.children.push(...items);if(this.children.length===items.length&&items[0]?.value!==undefined)this.value=items[0].value;}
    replaceChildren(){this.children=[];this.value="";}
    addEventListener(){}
    getContext(){return context2d;}
}
class MockImage {set src(value){assert(value.startsWith("data:image/png;base64,"));queueMicrotask(()=>this.onload());}}
const elements=new Map();
const document={getElementById:id=>{if(!elements.has(id))elements.set(id,new Element());return elements.get(id);},createElement:()=>new Element()};
document.getElementById("side").value="a";
const ctx=vm.createContext({document,Image:MockImage,queueMicrotask,console,transforms});
vm.runInContext(script,ctx);
const tested=await vm.runInContext(`(async()=>{let n=0;for(let i=0;i<DATA.length;i++){
  $("study").value=i;configureStudy();const study=DATA[i];
  for(const [condition,variants] of Object.entries(study.rows))for(const [variant,frames] of Object.entries(variants))for(const cases of Object.values(frames))for(const [method,r] of Object.entries(cases)){
    $("condition").value=condition;$("variant").value=variant;$("tile").value=r.pair;$("side").value=r.query_side;$("trial").value=r.trial;$("method").value=method;
    transforms.length=0;
    await render();
    if(transforms.length!==2||transforms[0][0]!==r.true_x+.5||transforms[0][1]!==r.true_y+.5||transforms[1][0]!==r.pred_x+.5||transforms[1][1]!==r.pred_y+.5)throw Error("Wrong footprint centers");
    if($("verdict").textContent!==(r.joint_success?"Correct camera pose":"Incorrect camera pose"))throw Error("Wrong verdict");
    if($("bars").children.length!==3)throw Error("Missing pipeline metrics");
    if($("center").textContent!==r.center_error_px.toFixed(2))throw Error("Wrong center error");
    const trust=study.confidence?.[condition]?.[r.pair+"_"+r.query_side+"_"+r.trial];
    const visible=!!trust&&variant==="adapted"&&method==="gated_positive";
    if($("confidence").hidden===visible)throw Error("Wrong confidence visibility");
    if(visible&&$("baseProbability").textContent!==(100*trust.base).toFixed(1)+"%")throw Error("Wrong confidence probability");
    n++;
  }
}return n;})()`,ctx);
assert(tested>0);console.log("Visibility inspector case checks:",tested);
