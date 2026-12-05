// PinglyMotion in the browser (docs/tryweb/, WP-05): the page's own words in six languages, then the
// program itself (Qt for WebAssembly: PinglyMotion.js, .wasm and .data from this website, nothing else).
// The program's own menus are in English. The front page links here as app/?lang=<language>.
'use strict';
(function () {
  var TEXT = {
    en: {
      title: 'PinglyMotion in the browser',
      loading: 'Loading PinglyMotion. The first time this is a download of about 45 MB, so it can take a minute.',
      privacy: 'Nothing you make leaves your computer: the program runs inside this browser tab. Save and Export give you an ordinary download.',
      home: 'Back to the website',
      failedTitle: 'PinglyMotion could not start in this browser',
      failed: 'It needs a browser on a computer with WebGL 2 switched on, such as a recent Chrome, Edge or Firefox. Phones and tablets are not supported.',
      download: 'Download the program instead',
      mockup: 'Open the mockup',
      missing: 'The browser version is being rebuilt right now. Try again later, or download the program.'
    },
    no: {
      title: 'PinglyMotion i nettleseren',
      loading: 'Laster PinglyMotion. Første gang er det en nedlasting på omtrent 45 MB, så det kan ta et minutt.',
      privacy: 'Ingenting du lager forlater datamaskinen din: programmet kjører inne i denne fanen. Lagre og Eksporter gir deg en vanlig nedlasting.',
      home: 'Tilbake til nettsiden',
      failedTitle: 'PinglyMotion kunne ikke starte i denne nettleseren',
      failed: 'Den trenger en nettleser på en datamaskin med WebGL 2 slått på, for eksempel en ny Chrome, Edge eller Firefox. Mobil og nettbrett støttes ikke.',
      download: 'Last ned programmet i stedet',
      mockup: 'Åpne mockupen',
      missing: 'Nettleserversjonen bygges på nytt akkurat nå. Prøv igjen senere, eller last ned programmet.'
    },
    de: {
      title: 'PinglyMotion im Browser',
      loading: 'PinglyMotion wird geladen. Beim ersten Mal sind das etwa 45 MB, das kann eine Minute dauern.',
      privacy: 'Nichts, was du machst, verlässt deinen Computer: Das Programm läuft in diesem Browser-Tab. Speichern und Exportieren geben dir einen normalen Download.',
      home: 'Zurück zur Website',
      failedTitle: 'PinglyMotion konnte in diesem Browser nicht starten',
      failed: 'Es braucht einen Browser auf einem Computer mit eingeschaltetem WebGL 2, zum Beispiel ein aktuelles Chrome, Edge oder Firefox. Handys und Tablets werden nicht unterstützt.',
      download: 'Stattdessen das Programm herunterladen',
      mockup: 'Mockup öffnen',
      missing: 'Die Browser-Version wird gerade neu gebaut. Versuch es später noch einmal, oder lade das Programm herunter.'
    },
    pl: {
      title: 'PinglyMotion w przeglądarce',
      loading: 'Wczytywanie PinglyMotion. Za pierwszym razem to około 45 MB do pobrania, więc może potrwać minutę.',
      privacy: 'Nic, co zrobisz, nie opuszcza twojego komputera: program działa w tej karcie przeglądarki. Zapisz i Eksportuj dają zwykłe pobranie pliku.',
      home: 'Wróć do strony',
      failedTitle: 'PinglyMotion nie mógł się uruchomić w tej przeglądarce',
      failed: 'Potrzebna jest przeglądarka na komputerze z włączonym WebGL 2, na przykład nowy Chrome, Edge lub Firefox. Telefony i tablety nie są obsługiwane.',
      download: 'Pobierz program zamiast tego',
      mockup: 'Otwórz makietę',
      missing: 'Wersja w przeglądarce jest właśnie budowana od nowa. Spróbuj później albo pobierz program.'
    },
    nl: {
      title: 'PinglyMotion in de browser',
      loading: 'PinglyMotion wordt geladen. De eerste keer is dat een download van ongeveer 45 MB, dus het kan een minuut duren.',
      privacy: 'Niets wat je maakt verlaat je computer: het programma draait in dit browsertabblad. Opslaan en Exporteren geven je een gewone download.',
      home: 'Terug naar de website',
      failedTitle: 'PinglyMotion kon niet starten in deze browser',
      failed: 'Het heeft een browser nodig op een computer met WebGL 2 aan, zoals een recente Chrome, Edge of Firefox. Telefoons en tablets worden niet ondersteund.',
      download: 'Download het programma in plaats daarvan',
      mockup: 'Open de mockup',
      missing: 'De browserversie wordt op dit moment opnieuw gebouwd. Probeer het later nog eens, of download het programma.'
    },
    ja: {
      title: 'ブラウザで動く PinglyMotion',
      loading: 'PinglyMotion を読み込んでいます。初回は約 45 MB のダウンロードなので、1 分ほどかかることがあります。',
      privacy: '作ったものがあなたのコンピューターの外に出ることはありません。プログラムはこのブラウザのタブの中で動きます。保存と書き出しは普通のダウンロードになります。',
      home: 'ウェブサイトに戻る',
      failedTitle: 'このブラウザでは PinglyMotion を起動できませんでした',
      failed: 'WebGL 2 が有効なコンピューターのブラウザ（最近の Chrome、Edge、Firefox など）が必要です。スマートフォンとタブレットには対応していません。',
      download: '代わりにプログラムをダウンロードする',
      mockup: 'モックアップを開く',
      missing: 'ブラウザ版は今、作り直しているところです。あとでもう一度試すか、プログラムをダウンロードしてください。'
    }
  };

  function pickLanguage() {
    var asked = new URLSearchParams(location.search).get('lang');
    if (asked && TEXT[asked]) return asked;
    var list = navigator.languages || [navigator.language || 'en'];
    for (var i = 0; i < list.length; i++) {
      var code = String(list[i]).toLowerCase().split('-')[0];
      if (code === 'nb' || code === 'nn') code = 'no';
      if (TEXT[code]) return code;
    }
    return 'en';
  }

  var lang = pickLanguage();
  var words = TEXT[lang];
  document.documentElement.lang = lang;
  document.title = words.title;
  document.querySelectorAll('[data-t]').forEach(function (el) {
    var key = el.getAttribute('data-t');
    if (words[key]) el.textContent = words[key];
  });
  document.querySelectorAll('a#home').forEach(function (a) {
    a.href = lang === 'en' ? '../index.html' : '../index.' + lang + '.html';
  });
  document.querySelectorAll('a[href="../download.html"]').forEach(function (a) {
    a.href = '../download.html#' + lang;
  });

  // the page that says the program is not here (unavailable.html) stops here
  var screen = document.getElementById('screen');
  if (!screen) return;
  var loading = document.getElementById('loading');
  var failed = document.getElementById('failed');
  function fail(why) {
    if (why) console.error('PinglyMotion web:', why);
    loading.hidden = true;
    screen.hidden = true;
    failed.hidden = false;
  }

  window.addEventListener('load', function () {
    var probe = document.createElement('canvas');
    if (!probe.getContext('webgl2')) { fail('no WebGL 2'); return; }
    // the entry function's name comes from Qt's own page (written in by tools/site/build_tryweb.py)
    var name = document.documentElement.getAttribute('data-entry') || 'PinglyMotion_entry';
    var entry = window[name] || window.PinglyMotion_entry || window.pinglymotion_entry || window.createQtAppInstance;
    if (typeof window.qtLoad !== 'function' || typeof entry !== 'function') { fail('program files missing'); return; }
    window.qtLoad({
      qt: {
        entryFunction: entry,
        containerElements: [screen],
        onLoaded: function () {
          loading.hidden = true; failed.hidden = true;
          // keys go to the program at once (Esc closes its first dialog), as on Qt's own page
          setTimeout(function () {
            var target = screen.querySelector('input, textarea, [contenteditable="true"], [tabindex]:not([tabindex="-1"])');
            if (!target) { screen.tabIndex = -1; target = screen; }
            target.focus({ preventScroll: true });
          }, 0);
        },
        onExit: function (data) { fail('the program ended' + (data && data.text ? ': ' + data.text : '')); }
      }
    }).catch(function (e) { fail(e && e.message ? e.message : String(e)); });
  });
})();
