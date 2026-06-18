/* Bulk vocabulary seeder
   Usage: node scripts/seed_vocab.js
   Appends many timestamped JSONL entries to data/vocabulary.jsonl
*/
const fs = require('fs');
const path = require('path');

const outPath = path.join(__dirname, '..', 'data', 'vocabulary.jsonl');

const now = () => {
  const d = new Date();
  const pad = (n) => (n<10? '0'+n : ''+n);
  return `${d.getFullYear()}-${pad(d.getMonth()+1)}-${pad(d.getDate())} ${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}`;
}

// Languages and a small set of common phrases with translations.
const phrases = [
  ["hello","bonjour","fr"],
  ["hello","hola","es"],
  ["hello","hallo","de"],
  ["hello","ciao","it"],
  ["hello","hej","sv"],
  ["hello","olá","pt"],
  ["hello","مرحبا","ar"],
  ["hello","こんにちは","ja"],
  ["hello","你好","zh"],
  ["hello","नमस्ते","hi"],

  ["thank you","merci","fr"],
  ["thank you","gracias","es"],
  ["thank you","danke","de"],
  ["thank you","grazie","it"],
  ["thank you","tack","sv"],
  ["thank you","obrigado","pt"],
  ["thank you","شكرا","ar"],
  ["thank you","ありがとう","ja"],
  ["thank you","谢谢","zh"],
  ["thank you","धन्यवाद","hi"],

  ["yes","oui","fr"],
  ["no","non","fr"],
  ["yes","sí","es"],
  ["no","no","es"],
  ["yes","ja","de"],
  ["no","nein","de"],
  ["please","s'il vous plaît","fr"],
  ["please","por favor","es"],
  ["please","per favore","it"],

  ["good morning","bonjour","fr"],
  ["good night","bonne nuit","fr"],
  ["how are you","comment ça va","fr"],

  ["i love you","je t'aime","fr"],
  ["i love you","te quiero","es"],
  ["i love you","ich liebe dich","de"],
  ["i love you","ti amo","it"],

  ["water","eau","fr"],
  ["food","nourriture","fr"],
  ["bathroom","toilettes","fr"],

  ["friend","ami","fr"],
  ["beautiful","beau","fr"]
];

// Map short codes to language names used in project (to match existing file forms)
const langMap = {
  fr: 'francais',
  es: 'spanish',
  de: 'deutsch',
  it: 'italiano',
  sv: 'swedish',
  pt: 'portuguese',
  ar: 'arabe',
  ja: 'japanese',
  zh: 'chinese',
  hi: 'hindi'
};

let lines = [];
for (let chcp 65001
$OutputEncoding = [System.Text.Encoding]::UTF8i=0;i<phrases.length;i++){
  const [src,tgt,code] = phrases[i];
  const lang = langMap[code] || code;
  const obj = { timestamp: now(), source: src, target: tgt, lang: lang };
  lines.push(JSON.stringify(obj));
}

// To bulk up, create permutations and simple variants
const baseWords = ['hello','world','thank you','please','yes','no','food','water','friend','beautiful'];
const extraLangs = ['fr','es','de','it','sv','pt','ar','ja','zh','hi'];
// create permutations up to 500 entries
for (let i=0;i<500 && lines.length<1200;i++){
  const src = baseWords[Math.floor(Math.random()*baseWords.length)];
  const code = extraLangs[Math.floor(Math.random()*extraLangs.length)];
  const lang = langMap[code] || code;
  // naive target: prefix language code + src to make unique but readable if translation unknown
  const tgt = `${lang}_${src.replace(/\s+/g,'_')}`;
  const obj = { timestamp: now(), source: src, target: tgt, lang: lang };
  lines.push(JSON.stringify(obj));
}

fs.appendFileSync(outPath, lines.join('\n') + '\n', {encoding:'utf8'});
console.log(`Appended ${lines.length} entries to ${outPath}`);
