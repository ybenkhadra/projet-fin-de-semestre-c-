const express = require('express');
const bodyParser = require('body-parser');
const { spawn } = require('child_process');
const path = require('path');

const app = express();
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

app.get('/', (req, res) => {
  res.sendFile(path.join(__dirname, 'index.html'));
});

const port = process.env.PORT || 3000;
app.listen(port, () => console.log(`Web wrapper listening on http://localhost:${port}`));
