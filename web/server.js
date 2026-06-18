const express = require('express');
const bodyParser = require('body-parser');
const { spawn } = require('child_process');
const path = require('path');

const app = express();
const fs = require('fs');
app.use(bodyParser.json());

// Path to the C CLI binary
const BIN = path.join(__dirname, '..', 'bin', process.platform === 'win32' ? 'app.exe' : 'app');

app.post('/translate', (req, res) => {
  const { text, language } = req.body || {};
  if (!text || !language) return res.status(400).json({ status: 'error', message: 'text and language required' });

  const args = ['--force-demo', '--translate', text, language];

  const child = spawn(BIN, args, { env: process.env });

  let out = '';
  let err = '';
  child.stdout.on('data', (c) => out += c.toString());
  child.stderr.on('data', (c) => err += c.toString());

  child.on('close', (code) => {
    if (code !== 0) {
      return res.status(500).json({ status: 'error', message: err || 'backend failed', code });
    }
    try {
      const parsed = JSON.parse(out);
      return res.json(parsed);
    } catch (e) {
      return res.status(500).json({ status: 'error', message: 'invalid backend output', raw: out });
    }
  });
});

// Serve a small local dictionary (data/local_dictionary.jsonl) as JSON
app.get('/local-dictionary', (req, res) => {
  const file = path.join(__dirname, '..', 'data', 'local_dictionary.jsonl');
  fs.readFile(file, 'utf8', (err, data) => {
    if (err) return res.status(500).json({ status: 'error', message: 'could not read local dictionary' });
    const lines = data.split(/\r?\n/).filter(Boolean);
    const parsed = lines.map((l) => {
      try { return JSON.parse(l); } catch (e) { return null; }
    }).filter(Boolean);
    return res.json({ status: 'success', entries: parsed });
  });
});

// Return a deduplicated list of supported languages from the local dictionary
app.get('/languages', (req, res) => {
  const file = path.join(__dirname, '..', 'data', 'local_dictionary.jsonl');
  fs.readFile(file, 'utf8', (err, data) => {
    if (err) return res.status(500).json({ status: 'error', message: 'could not read local dictionary' });
    const lines = data.split(/\r?\n/).filter(Boolean);
    const langs = new Set();
    lines.forEach((l) => {
      try {
        const obj = JSON.parse(l);
        if (obj && obj.lang) langs.add(String(obj.lang));
      } catch (e) {
        // ignore
      }
    });
    const arr = Array.from(langs).sort((a,b) => a.localeCompare(b));
    return res.json({ status: 'success', languages: arr, count: arr.length });
  });
});

// Serve sample sentences for quick demos
app.get('/samples', (req, res) => {
  const file = path.join(__dirname, '..', 'data', 'sample_sentences.txt');
  fs.readFile(file, 'utf8', (err, data) => {
    if (err) return res.status(500).json({ status: 'error', message: 'could not read samples' });
    const lines = data.split(/\r?\n/).filter(Boolean);
    return res.json({ status: 'success', samples: lines });
  });
});

app.get('/', (req, res) => {
  res.sendFile(path.join(__dirname, 'index.html'));
});

const port = process.env.PORT || 3000;
app.listen(port, () => console.log(`Web wrapper listening on http://localhost:${port}`));
