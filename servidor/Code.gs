// Servidor gratuito en Google Apps Script. No guarda los correos de forma permanente.
function doGet(e) {
  var p = (e && e.parameter) || {};
  var correo = String(p.correo || '').trim().toLowerCase();
  if (!/^[^@\s,;]+@[^@\s,;]+\.[^@\s,;]+$/.test(correo)) return texto('ERROR: correo no valido');
  var cache = CacheService.getScriptCache();
  var lock = LockService.getScriptLock();
  lock.waitLock(10000);
  try {
    if (p.accion === 'enviar') {
      if (cache.get('espera_' + correo)) return texto('ERROR: espera un minuto');
      var letras = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
      var codigo = '';
      for (var i = 0; i < 6; i++) codigo += letras.charAt(Math.floor(Math.random() * letras.length));
      MailApp.sendEmail(correo, 'Tu codigo del mod', 'Tu codigo es: ' + codigo + '\nCaduca en 10 minutos.\nSi no lo has pedido tu, ignora este correo.');
      cache.put('codigo_' + correo, codigo, 600);
      cache.put('fallos_' + correo, '0', 600);
      cache.put('espera_' + correo, '1', 60);
      return texto('OK');
    }
    if (p.accion === 'comprobar') {
      var bueno = cache.get('codigo_' + correo);
      var fallos = Number(cache.get('fallos_' + correo) || 0);
      if (!bueno || fallos >= 5) return texto('ERROR: codigo caducado, pide otro');
      if (String(p.codigo || '').trim().toUpperCase() !== bueno) {
        cache.put('fallos_' + correo, String(fallos + 1), 600);
        return texto('ERROR: codigo incorrecto');
      }
      cache.remove('codigo_' + correo);
      return texto('OK');
    }
    return texto('ERROR: accion desconocida');
  } catch (err) {
    return texto('ERROR: no se pudo enviar');
  } finally {
    lock.releaseLock();
  }
}
function texto(t) {
  return ContentService.createTextOutput(t);
}
