// Placa simulada para la web del móvil (components/espresso/web/cafe.html) dentro del simulador.
// Sustituye fetch por las mismas rutas y respuestas que da la placa (ver tests/web/servidor.py).
// Los datos viven en la página del simulador (window.parent.SIM), así móvil y pantalla comparten cafés y tiros.
(function () {
  var SIM = null;  // la página del simulador lo crea; puede cargar después que este marco
  var PUNTO = [[10, 35], [7, 28], [5, 21]];
  var OCUPADA = [409, 'Termina el tiro y vuelve a intentarlo'];

  function de(id) { return SIM.tiros.filter(function (t) { return t.cafe === id; }).sort(function (a, b) { return b.num - a.num; }); }

  function datos() {
    return {
      hoy: SIM.hoy(), puede: !SIM.ocupada(), en_uso: SIM.uso, max: 6,
      cafes: SIM.cafes.map(function (c) {
        var ts = de(c.id), ok = ts.filter(function (t) { return !t.prueba && !t.raro; });
        var mejor = ok.find(function (t) { return t.fav; }) ||
          ok.find(function (t) { return t.sabor === 2 && t.dmin <= t.seg && t.seg <= t.dmin + 5; }) || null;
        var k = c.cata;
        return Object.assign({}, c, {
          n: ts.length, ultimo: ts.length ? ts[0].num : null, mejor: mejor,
          punto: k.hasta ? [k.desde, k.hasta] : PUNTO[c.tueste],
          consejo: SIM.consejoMolino(c), hoy: null
        });
      })
    };
  }

  function orden(o) {
    var que = o.que, ocupada = SIM.ocupada(), i, c;
    if (['usar', 'cafe', 'borrar_cafe', 'cata'].indexOf(que) >= 0) {
      i = +o.cafe;
      c = SIM.cafes.find(function (x) { return x.id === i; });
      if (!c && !(que === 'cafe' && i === 0)) return [404, 'Ese café ya no está'];
      if (que === 'cata') {
        var n = (+(o.sabores || 0)).toString(2).split('1').length - 1;
        if (n > 4) return [400, 'Como mucho, 4 sabores'];
        ['sabores', 'acidez', 'dulzor', 'cuerpo', 'desde', 'hasta'].forEach(function (k) { if (k in o) c.cata[k] = +o[k]; });
        if ('nota' in o) c.cata.nota = o.nota;
        if (!c.cata.hasta) c.cata.desde = 0;
        SIM.cambio();
        return [200, 0];
      }
      if (ocupada) return OCUPADA;
      if (que === 'usar') SIM.uso = i;
      else if (que === 'borrar_cafe') {
        if (SIM.cafes.length === 1) return [409, 'Tiene que quedar al menos un café'];
        SIM.cafes.splice(SIM.cafes.indexOf(c), 1);
        if (SIM.uso === i) SIM.uso = SIM.cafes[0].id;
      } else {
        if ('nombre' in o && !o.nombre.trim()) return [400, 'Ponle un nombre'];
        if (!c) {
          if (SIM.cafes.length === 6) return [409, 'Ya tienes 6 cafés: elimina uno'];
          i = ++SIM.ultId;
          c = { id: i, nombre: '', tueste: 1, dia: null, dosis: 18, ratio: 2, dmin: 18, temp: 93, dial: 15,
            cata: { sabores: 0, acidez: 0, dulzor: 0, cuerpo: 0, nota: '', desde: 0, hasta: 0 } };
          SIM.cafes.push(c);
        }
        if ('nombre' in o) c.nombre = o.nombre.trim();
        ['tueste', 'dmin', 'temp'].forEach(function (k) { if (k in o) c[k] = parseInt(o[k], 10); });
        ['dosis', 'ratio', 'dial'].forEach(function (k) { if (k in o) c[k] = parseFloat(o[k]); });
        if ('dia' in o) c.dia = +o.dia < 0 ? null : +o.dia;
      }
      SIM.cambio();
      return [200, i];
    }
    var t = SIM.tiros.find(function (x) { return x.num === +o.tiro; });
    if (!t) return [404, 'Ese tiro ya no está'];
    if (que === 'borrar_tiro') { SIM.tiros.splice(SIM.tiros.indexOf(t), 1); SIM.cambio(); return [200, 0]; }
    c = SIM.cafes.find(function (x) { return x.id === t.cafe; });
    if (que === 'receta') {
      if (ocupada) return OCUPADA;
      c.dosis = t.dosis; c.ratio = Math.round(t.taza / t.molido * 10) / 10; c.temp = t.temp; c.dial = t.dial;
      if (!(c.dmin <= t.seg && t.seg <= c.dmin + 5)) c.dmin = Math.max(10, Math.min(35, Math.round(t.seg) - 2));
      SIM.cambio();
      return [200, 0];
    }
    if ('sabor' in o) t.sabor = +o.sabor;
    if ('fav' in o) t.fav = o.fav === '1';
    if ('nota' in o) t.nota = o.nota;
    var nuevaReceta = de(t.cafe)[0] === t;
    if ('dial' in o) { t.dial = parseFloat(o.dial); if (nuevaReceta && c) c.dial = t.dial; }
    if ('temp' in o) { t.temp = +o.temp; if (nuevaReceta && c) c.temp = t.temp; }
    SIM.cambio();
    return [200, 0];
  }

  function respuesta(codigo, cuerpo) {
    return new Promise(function (ok) {
      setTimeout(function () {
        ok(new Response(JSON.stringify(cuerpo), { status: codigo, headers: { 'Content-Type': 'application/json' } }));
      }, 120);
    });
  }

  window.fetch = function (url, op) {
    SIM = window.parent && window.parent.SIM;
    if (!SIM) return Promise.reject(new Error('Simulador sin cargar'));
    var u = new URL(url, 'http://placa.local/');
    if (u.pathname === '/cafe/datos') return respuesta(200, datos());
    if (u.pathname === '/cafe/tiros') {
      var antes = +u.searchParams.get('antes') || 1e9;
      var ts = de(+u.searchParams.get('cafe')).filter(function (t) { return t.num < antes; });
      return respuesta(200, { tiros: ts.slice(0, 30), mas: ts.length > 30 });
    }
    if (u.pathname === '/cafe/orden' && op && op.body) {
      var o = {};
      String(op.body).split('&').forEach(function (p) { var kv = p.split('='); o[kv[0]] = decodeURIComponent(kv[1] || ''); });
      var r = orden(o);
      return respuesta(r[0], r[0] === 200 ? { ok: true, id: r[1] } : { error: r[1] });
    }
    return respuesta(404, { error: 'No existe en el simulador' });
  };
  // La descarga del CSV no tiene sentido aquí
  document.addEventListener('click', function (e) {
    var a = e.target.closest && e.target.closest('a[href$="tiros.csv"]');
    if (a) { e.preventDefault(); SIM.aviso('En el simulador no se descargan tiros'); }
  }, true);
})();
