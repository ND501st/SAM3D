const assert=require('node:assert/strict');
const fs=require('node:fs'), vm=require('node:vm'), path=require('node:path');
const source=file=>fs.readFileSync(path.join(__dirname,file+'.js'),'utf8');
const viewer=source('aircraft');
const upper=source('review').match(/function upper[\s\S]*?\n}/)[0];
const code=viewer.slice(viewer.indexOf('function indexAssignments'),viewer.indexOf('function indexAircraft'));
const sandbox=vm.createContext({});
vm.runInContext(upper+'\n'+code,sandbox);
const a={id:'a',parts:['a/launcher','a/radar']}, b={id:'b',parts:['b/launcher']};
const part={id:'a/launcher',layer:'equipment',parent:'a',
  states:[[0,1,0,0,0,0,'Local reserve',1000,'','a'],
          [0,2,0,0,0,0,'Transferring',1000,'','a'],
          [0,4,0,0,0,0,'In position',1000,'','b']]};
const raw={objects:new Map([[a.id,a],[b.id,b],[part.id,part]])};
sandbox.indexAssignments(raw);
for(const [time,owner] of [[1,'a'],[2,'a'],[3,'a'],[4,'b'],[10,'b'],[3,'a'],[4,'b'],[1,'a']]){
  sandbox.syncAssignments(raw,time);
  assert.equal(part.parent,owner);
  assert.equal(a.parts.includes(part.id),owner==='a');
  assert.equal(b.parts.includes(part.id),owner==='b');
  assert.equal(a.parts.length+b.parts.length,3);
}
// A new day can begin after the move, with only the carried-forward state.
part.states=part.states.slice(-1);
sandbox.indexAssignments(raw);
sandbox.syncAssignments(raw,10);
assert.equal(part.parent,'b');
console.log('Equipment ownership, road movement, rewind and day boundary passed.');
