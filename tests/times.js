// Helper of check_times.sh: "in" prints the inputs, "out" the page's own answers.
const fs = require('fs'), path = require('path');
const page = fs.readFileSync(path.join(__dirname, '../pages/start-dock.html'), 'utf8');
const cpp = fs.readFileSync(path.join(__dirname, '../src/prayer-tray.cpp'), 'utf8');
const a = page.indexOf('const prayTimes=(()=>{'), b = page.indexOf('})();', a) + 5;
const prayTimes = new Function('const P=n=>String(n).padStart(2,"0");\n' + page.slice(a, b) + '\nreturn prayTimes;')();
const block = cpp.slice(cpp.indexOf('CITIES[] = {'), cpp.indexOf('};', cpp.indexOf('CITIES[] = {')));
const cities = [...block.matchAll(/\{\s*(\d+)\s*,.*?(-?\d+\.\d+)\s*,\s*(-?\d+\.\d+)\s*\}/g)].map(m => m.slice(1).map(Number));
if (cities.length < 50) throw new Error('only ' + cities.length + ' cities found');
const Y = 2027, min = s => s.split(':').reduce((h, m) => h * 60 + +m, 0), out = [];
for (const [id, lat, lng] of cities)
  for (let d = new Date(Date.UTC(Y, 0, 1)); d.getUTCFullYear() === Y; d = new Date(+d + 864e5)) {
    const m = d.getUTCMonth() + 1, day = d.getUTCDate(), tz = m >= 3 && m <= 10 ? 1 : 0;
    if (process.argv[2] === 'in') { out.push([id, lat, lng, Y, m, day, tz].join(' ')); continue; }
    const t = prayTimes(Y, m, day, lat, lng, tz);
    out.push(`${id} ${Y}-${m}-${day} ` + [t.Fajr, t.Sunrise, t.Dhuhr, t.Asr, t.Maghrib, t.Isha].map(min).join(' '));
  }
process.stdout.write(out.join('\n') + '\n');
