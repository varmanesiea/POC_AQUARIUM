let ws = null;
let modeAuto = true;
let manState = { H: false, P: false, B: false };
let initDone = false;
const MAX = 60;
const hist = { t: [], o: [], p: [] };

function connect() {
  const badge = document.getElementById('status');
  if (!location.host) {
    badge.textContent = 'Démo hors-ligne';
    demo();
    return;
  }
  const proto = location.protocol === 'https:' ? 'wss:' : 'ws:';
  ws = new WebSocket(`${proto}//${location.host}/ws`);
  ws.onopen = () => {
    badge.textContent = 'Connecté';
    badge.className = 'badge ok';
  };
  ws.onmessage = e => update(JSON.parse(e.data));
  ws.onclose = () => {
    badge.textContent = 'Reconnexion...';
    badge.className = 'badge warn';
    setTimeout(connect, 2000);
  };
}

function send(obj) {
  if (ws && ws.readyState === 1) ws.send(JSON.stringify(obj));
}

function cmd(c) { send({ cmd: c }); }

function setMode(a) {
  modeAuto = a;
  document.getElementById('btnAuto').classList.toggle('active', a);
  document.getElementById('btnMan').classList.toggle('active', !a);
  document.getElementById('manPanel').classList.toggle('hide', a);
  apply();
}

function togMan(k) {
  manState[k] = !manState[k];
  document.getElementById('m' + k).classList.toggle('on', manState[k]);
  apply();
}

function apply() {
  send({
    cmd: 'set',
    autoMode: modeAuto,
    consigne: parseFloat(document.getElementById('iConsigne').value),
    o2Bas: parseFloat(document.getElementById('iO2bas').value),
    o2Haut: parseFloat(document.getElementById('iO2haut').value),
    servo: parseInt(document.getElementById('iServo').value),
    kp: parseFloat(document.getElementById('iKp').value),
    ki: parseFloat(document.getElementById('iKi').value),
    kd: parseFloat(document.getElementById('iKd').value),
    manHeat: manState.H,
    manPump: manState.P,
    manBub: manState.B
  });
}

function update(d) {
  document.getElementById('tEau').textContent = d.tEau.toFixed(2);
  document.getElementById('tAir').textContent = d.tAir.toFixed(1);
  document.getElementById('o2').textContent = d.o2.toFixed(2);
  document.getElementById('o2Sat').textContent = d.o2Sat.toFixed(2);
  document.getElementById('pid').textContent = d.pid.toFixed(1);
  document.getElementById('power').textContent = d.power.toFixed(2);
  document.getElementById('energy').textContent = d.energy.toFixed(3);
  document.getElementById('consigneLbl').textContent = d.consigne.toFixed(1);
  document.getElementById('o2BasLbl').textContent = d.o2Bas.toFixed(1);
  document.getElementById('servoVal').textContent = d.servo + '°';

  if (!initDone) {
    document.getElementById('iConsigne').value = d.consigne;
    document.getElementById('iO2bas').value = d.o2Bas;
    document.getElementById('iO2haut').value = d.o2Haut;
    document.getElementById('iKp').value = d.kp;
    document.getElementById('iKi').value = d.ki;
    document.getElementById('iKd').value = d.kd;
    initDone = true;
  }

  document.getElementById('l2').classList.toggle('on', d.heater);
  document.getElementById('l3').classList.toggle('on', d.pump);
  document.getElementById('l4').classList.toggle('on', d.bubbler);
  document.getElementById('l1').classList.toggle('on', d.tempOk);
  document.getElementById('l5').classList.toggle('on', d.alarm);

  const al = document.getElementById('alarm');
  if (d.alarm) {
    al.textContent = 'ALARME: ' + d.alarmMsg;
    al.className = 'badge warn';
  } else {
    al.textContent = 'Nominal';
    al.className = 'badge ok';
  }

  hist.t.push(d.tEau);
  hist.o.push(d.o2);
  hist.p.push(d.pid);
  if (hist.t.length > MAX) { hist.t.shift(); hist.o.shift(); hist.p.shift(); }
  draw();
}

function draw() {
  const c = document.getElementById('chart');
  const g = c.getContext('2d');
  const w = c.width, h = c.height;
  g.clearRect(0, 0, w, h);
  g.strokeStyle = '#1e293b';
  for (let i = 1; i < 5; i++) {
    g.beginPath(); g.moveTo(0, h*i/5); g.lineTo(w, h*i/5); g.stroke();
  }
  const serie = (arr, lo, hi, col) => {
    if (arr.length < 2) return;
    g.strokeStyle = col; g.lineWidth = 2;
    g.beginPath();
    arr.forEach((v, i) => {
      const x = (i / (MAX-1)) * w;
      const n = (v - lo) / (hi - lo);
      const y = h - Math.max(0.05, Math.min(0.95, n)) * h;
      if (i === 0) g.moveTo(x, y); else g.lineTo(x, y);
    });
    g.stroke();
  };
  serie(hist.p, 0, 100, '#22c55e');
  serie(hist.o, 4, 10, '#38bdf8');
  serie(hist.t, 18, 32, '#f97316');
}

function demo() {
  let t = 23.8, o = 6.4, e = 0.1;
  setInterval(() => {
    const pid = Math.max(0, Math.min(100, (25 - t) * 28));
    t += (pid/100) * 0.08 - 0.015;
    const bub = o < 7.6;
    o += bub ? 0.06 : -0.03;
    const p = 0.8 + (pid/100)*25 + (pid>2?4.2:0) + (bub?3:0);
    e += p * (0.5/3600);
    update({
      tEau: t, tAir: 21.4, o2: o, o2Sat: 8.26, pid: pid,
      heater: pid>2, pump: pid>2, bubbler: bub, servo: 0,
      alarm: false, alarmMsg: 'OK', bme1: true, bme2: true,
      power: p, energy: e, consigne: 25, o2Bas: 6.5, o2Haut: 7.8,
      kp: 18, ki: 0.45, kd: 4.5, autoMode: true
    });
  }, 500);
}

window.addEventListener('load', connect);
