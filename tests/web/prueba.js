// Recorrido completo de la página contra servidor.py. Con el servidor recién arrancado, en la consola de /cafe:
//   (await import('/prueba.js')).default()
export default async function prueba() {
  const R = [], ok = (n, c, x) => R.push((c ? 'ok ' : 'FALLO ') + n + (c ? '' : ' -> ' + JSON.stringify(x)));
  const W = (ms) => new Promise((r) => setTimeout(r, ms));
  const B = (t, n = 0) => [...document.querySelectorAll('button')].filter((b) => b.textContent === t || b.getAttribute('aria-label') === t)[n];
  const real = async () => (await fetch('/cafe/datos')).json(), tiros = async (c = 1) => (await (await fetch('/cafe/tiros?cafe=' + c)).json()).tiros;
  const escribe = (i, t) => { i.focus(); i.value = t; i.dispatchEvent(new Event('input', { bubbles: true })); };
  const aviso = () => document.getElementById('aviso').textContent, txt = () => document.getElementById('app').textContent;
  const modo = (m) => fetch('/cafe?modo=' + m);
  let d, t, i;

  await modo('normal');
  location.hash = '1'; await W(800);
  B('Usar como receta').click(); B('Usar como receta', 1).click(); await W(900);
  d = await real();
  ok('usar como receta', d.cafes[0].ratio === 2.3 && d.cafes[0].dial === 14 && txt().includes('Ya es tu receta') && aviso() === 'Receta guardada', [d.cafes[0], aviso()]);

  document.querySelector('.tiro .plano').click();
  B('Rico').click();
  i = document.querySelector('input');
  const mal = '<img src=x onerror=alert(1)>🍋 "é"\\ +&=%';
  escribe(i, mal); await W(300);
  ok('el campo no se recrea al pintar', i.isConnected && i.value === mal);
  i.onblur(); await W(900);
  t = (await tiros())[0];
  ok('sabor y nota guardados', t.sabor === 2 && t.nota === mal, t);
  ok('la nota no es HTML', !document.querySelector('img'));
  escribe(i, 'é'.repeat(60)); ok('nota de 80 bytes como mucho', new TextEncoder().encode(i.value).length === 80, i.value.length);
  escribe(i, mal); i.onblur(); await W(700);
  for (let k = 0; k < 3; k++) B('Molino: número, menos').click();
  ok('el dial se ve al momento', document.querySelectorAll('.paso b')[1].textContent === '13,75', document.querySelectorAll('.paso b')[1].textContent);
  await W(1800);
  t = (await tiros())[0]; d = await real();
  ok('el dial del último tiro cambia la receta', t.dial === 13.75 && d.cafes[0].dial === 13.75, [t.dial, d.cafes[0].dial]);
  B('Molino: vuelta, más').click();
  ok('la vuelta y el número van aparte', [...document.querySelectorAll('.paso b')].slice(0, 2).map((x) => x.textContent).join() === '1,13,75', document.querySelector('.paso b').textContent);
  await W(1800);
  d = await real();
  ok('la vuelta cambia la receta', d.cafes[0].dial === 33.75 && txt().includes('molino 1 · 13,75'), d.cafes[0].dial);
  B('Molino: vuelta, menos').click(); B('Molino: vuelta, menos').click(); await W(1800);
  ok('no hay vuelta menos uno', (await real()).cafes[0].dial === 13.75);
  B('Hacer favorito').click(); await W(900);
  ok('favorito', (await tiros())[0].fav && txt().includes('Es favorito'));

  document.querySelectorAll('.tiro .plano')[2].click();
  B('Temperatura, menos').click(); await W(1800);
  d = await real();
  ok('un tiro anterior no cambia la receta', (await tiros())[2].temp === 93 && d.cafes[0].temp === 94, [(await tiros())[2].temp, d.cafes[0].temp]);
  B('Borrar tiro').click(); ok('borrar pide confirmación', !!B('Sí, borrar'));
  B('Sí, borrar').click(); await W(900);
  ok('tiro borrado', (await tiros())[2].num === 43 && !B('Sí, borrar'), (await tiros())[2].num);
  B('Ver más').click(); await W(900);
  ok('ver más', document.querySelectorAll('.tiro').length === 45 && !B('Ver más'), document.querySelectorAll('.tiro').length);

  B('Cata').click(); B('Chocolate').click(); B('Tostado').click();
  ok('4 sabores como mucho', aviso() === 'Como mucho, 4 sabores', aviso());
  B('Dulzor 4').click(); await W(1800);
  d = await real();
  ok('cata guardada', d.cafes[0].cata.sabores === (0b10011 | 64) && d.cafes[0].cata.dulzor === 0 && d.cafes[0].cata.acidez === 4, d.cafes[0].cata);
  B('Listo').click();

  B('Editar').click();
  i = document.querySelector('.panel input');
  escribe(i, ''); await W(1800); ok('sin nombre avisa', aviso() === 'Ponle un nombre', aviso());
  escribe(i, 'Guji natural'); B('Dosis, más').click(); B('Tostado hace, más').click(); B('Listo').click(); await W(1200);
  d = await real();
  ok('café editado', d.cafes[0].nombre === 'Guji natural' && d.cafes[0].dosis === 17.5 && d.hoy - d.cafes[0].dia === 14, d.cafes[0]);

  // cambio hecho en la placa con la página abierta: editar otra cosa no lo deshace
  await fetch('/prueba/placa?campo=ratio&valor=1.9');
  B('Editar').click(); B('Temperatura, más').click(); B('Listo').click(); await W(1200);
  d = await real();
  ok('no pisa lo cambiado en la placa', d.cafes[0].ratio === 1.9 && d.cafes[0].temp === 95 && txt().includes('1:1,9'), d.cafes[0]);

  B('‹ Tus recetas').click(); await W(700);
  B('Usar Sumatra').click(); await W(700);
  d = await real(); ok('usar', d.en_uso === 3 && aviso() === 'Sumatra en uso', aviso());
  B('Miel').click(); ok('filtrar por sabor', document.querySelectorAll('.tarjeta').length === 1); B('Miel').click();

  B('Café nuevo').click(); B('Café nuevo') && B('Café nuevo').click(); await W(1500);
  ok('doble toque crea uno solo', (await real()).cafes.length === 4, (await real()).cafes.length);
  ok('café nuevo abre su ficha', location.hash === '#4' && !!document.querySelector('.panel'), location.hash);
  B('Claro').click(); await W(1800);
  d = await real(); t = d.cafes.find((c) => c.id === 4);
  ok('parte de la receta de su tueste', t.ratio === 2.2 && t.dmin === 20 && t.tueste === 0, t);
  B('Eliminar café').click(); B('Sí, eliminar. Sus tiros se conservan').click(); await W(1200);
  d = await real(); ok('café eliminado', d.cafes.length === 3 && location.hash === '' && aviso() === 'Café eliminado', [location.hash, aviso()]);

  await modo('ocupada');
  B('Usar Brasil Cerrado').click(); await W(900);
  ok('en pleno tiro no cambia', aviso() === 'Termina el tiro y vuelve a intentarlo' && (await real()).en_uso === 3, aviso());
  location.hash = '1'; await W(900);
  B('Editar').click(); B('Dosis, más').click(); await W(1800);
  ok('y vuelve a lo guardado', document.querySelector('.panel').textContent.includes('17,5 g'), document.querySelector('.panel').textContent);
  B('Listo').click();

  await modo('lenta');
  B('Cata').click(); B('Cuerpo 5').click(); await W(1500); B('Acidez 1').click(); await W(8500);
  d = await real();
  ok('con la placa lenta no se pierde nada', d.cafes[0].cata.cuerpo === 5 && d.cafes[0].cata.acidez === 1 && B('Acidez 1').getAttribute('aria-pressed') === 'true', d.cafes[0].cata);
  B('Listo').click();

  await modo('sinhora');
  location.hash = ''; await W(900); location.hash = '1'; await W(900);
  B('Editar').click();
  ok('sin hora de red', txt().includes('sin fecha de tueste') && B('Tostado hace, más').disabled && document.querySelector('.paso b').textContent === '—');
  B('Listo').click();
  await modo('caida');
  document.querySelector('.tiro .plano').click(); B('Amargo').click(); await W(1500);
  ok('placa caída avisa', aviso() === 'No se ha guardado: la placa no responde', aviso());
  ok('y no enseña como guardado lo que no lo está', B('Rico').getAttribute('aria-pressed') === 'true' && B('Amargo').getAttribute('aria-pressed') === 'false' && txt().includes('Sin conexión con la placa'));
  await modo('normal'); await W(5000);
  ok('al volver se reconecta sola', B('Rico').getAttribute('aria-pressed') === 'true' && !txt().includes('Sin conexión'));
  ok('sin desplazamiento lateral', document.documentElement.scrollWidth <= innerWidth);
  return R.join('\n');
}
