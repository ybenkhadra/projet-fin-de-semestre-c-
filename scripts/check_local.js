const fs = require('fs');
const path = require('path');
const file = path.join(__dirname, '..', 'data', 'local_dictionary.jsonl');
const data = fs.readFileSync(file,'utf8').trim().split(/\r?\n/).map(l=>{try{return JSON.parse(l)}catch(e){return {err:e.toString(),line:l}}});
const src = 'this is my end of year project';
const found = data.filter(d=>d && d.source && d.source.toLowerCase()===src.toLowerCase());
console.log('Found', found.length, 'entries matching source');
found.forEach((f,i)=>console.log(i, JSON.stringify(f)));
