(function () {
  'use strict';
  var docEl = document.documentElement;
  var articles = document.querySelectorAll('article');
  var sidebar = document.getElementById('sidebar');
  var backdrop = document.getElementById('sidebar-backdrop');
  var menuToggle = document.getElementById('menu-toggle');
  var sidebarClose = document.getElementById('sidebar-close');
  var nav = document.getElementById('nav');
  var search = document.getElementById('search');
  var searchClear = document.getElementById('search-clear');
  var results = document.getElementById('search-results');
  var status = document.getElementById('search-status');
  var tocAside = document.getElementById('toc');
  var tocList = document.getElementById('toc-list');
  var pager = document.getElementById('pager');
  var lightbox = document.getElementById('lightbox');
  var full = document.getElementById('image-full');
  var viewport = lightbox.querySelector('.lightbox-viewport');
  var imageTitle = document.getElementById('image-title');
  var imageCounter = document.getElementById('image-counter');
  var imagePrev = document.getElementById('image-prev');
  var imageNext = document.getElementById('image-next');
  var imageCaption = document.getElementById('image-caption');
  var closeButton = document.getElementById('image-close');
  var fitButton = document.getElementById('image-fit');
  var backButton = document.getElementById('reader-back');
  var topButton = document.getElementById('reader-top');
  var printAllButton = document.getElementById('print-all-btn');
  var previousFocus = null, drawerFocus = null;
  var currentArticle = null, activeResultIndex = -1, currentGallery = [], galleryIndex = -1;
  var index = [], depth = 0, routed = false, scrollTimer, tocTimer, jumpTimer, printingAll = false;
  var historyReady = !!(window.history && history.replaceState && history.back);
  var mobileQuery = window.matchMedia ? window.matchMedia('(max-width: 760px)') : null;
  var inlineTocQuery = window.matchMedia ? window.matchMedia('(max-width: 1359px)') : null;
  var FILTER_ARTICLES = {keynames: true, parameters: true, troubleshooting: true, glossary: true};
  var currentTocEntries = [];

  function isMobile() { return mobileQuery ? mobileQuery.matches : window.innerWidth <= 760; }
  function useInlineToc() { return inlineTocQuery ? inlineTocQuery.matches : window.innerWidth <= 1359; }
  function text(node) { return node ? (node.textContent || node.innerText || '') : ''; }
  function compact(value) { return value.toLowerCase().replace(/\s+/g, ''); }
  function tokenize(raw) {
    var parts = raw.toLowerCase().trim().split(/[\s\u3000]+/), out = [], i;
    for (i = 0; i < parts.length; i++) if (parts[i]) out.push(parts[i]);
    return out;
  }
  function storageGet(key) {
    try { return window.localStorage.getItem(key); } catch (e) { return null; }
  }
  function storageSet(key, val) {
    try { window.localStorage.setItem(key, val); } catch (e) { /* Ignore restricted storage. */ }
  }

  /* Theme picker */
  var themeButtons = document.querySelectorAll('[data-theme-choice]');
  function showTheme(theme) {
    docEl.setAttribute('data-theme', theme === 'light' ? 'light' : 'dark');
    for (var j = 0; j < themeButtons.length; j++) {
      themeButtons[j].setAttribute('aria-pressed', themeButtons[j].getAttribute('data-theme-choice') === docEl.getAttribute('data-theme') ? 'true' : 'false');
    }
  }
  showTheme(docEl.getAttribute('data-theme'));
  for (var t = 0; t < themeButtons.length; t++) {
    themeButtons[t].addEventListener('click', function () {
      var theme = this.getAttribute('data-theme-choice');
      showTheme(theme);
      storageSet('qkm-manual-theme', theme);
    });
  }

  /* Mobile drawer */
  function openDrawer() {
    if (!isMobile() || docEl.className.indexOf('nav-open') >= 0) return;
    drawerFocus = document.activeElement;
    docEl.classList.add('nav-open');
    backdrop.hidden = false;
    menuToggle.setAttribute('aria-expanded', 'true');
    sidebarClose.focus();
  }
  function closeDrawer(restoreFocus) {
    if (!docEl.classList.contains('nav-open')) return;
    docEl.classList.remove('nav-open');
    backdrop.hidden = true;
    menuToggle.setAttribute('aria-expanded', 'false');
    if (restoreFocus && drawerFocus && drawerFocus.focus) drawerFocus.focus();
  }
  menuToggle.addEventListener('click', function () {
    if (docEl.classList.contains('nav-open')) closeDrawer(true); else openDrawer();
  });
  sidebarClose.addEventListener('click', function () { closeDrawer(true); });
  backdrop.addEventListener('click', function () { closeDrawer(true); });

  /* Collapsible sidebar groups (all expanded by default) */
  var collapsedGroups = {};
  try {
    var savedGroups = storageGet('qkm-manual-nav-collapsed');
    if (savedGroups) collapsedGroups = JSON.parse(savedGroups) || {};
  } catch (e) { collapsedGroups = {}; }
  function initNavGroups() {
    var children = Array.prototype.slice.call(nav.children), group = null, items = null, idx = 0;
    for (var i = 0; i < children.length; i++) {
      var el = children[i];
      if (el.tagName === 'P' && el.classList.contains('nav-heading')) {
        var label = text(el).trim();
        group = document.createElement('div');
        group.className = 'nav-group';
        var btn = document.createElement('button');
        btn.type = 'button';
        btn.className = 'nav-group-toggle';
        btn.textContent = label;
        btn.setAttribute('data-group-key', label);
        items = document.createElement('div');
        items.className = 'nav-group-items';
        items.id = 'nav-group-items-' + (idx++);
        btn.setAttribute('aria-controls', items.id);
        var isCollapsed = !!collapsedGroups[label];
        btn.setAttribute('aria-expanded', isCollapsed ? 'false' : 'true');
        items.hidden = isCollapsed;
        (function (button, list, key) {
          button.addEventListener('click', function () {
            var expand = list.hidden;
            list.hidden = !expand;
            button.setAttribute('aria-expanded', expand ? 'true' : 'false');
            if (expand) delete collapsedGroups[key]; else collapsedGroups[key] = 1;
            storageSet('qkm-manual-nav-collapsed', JSON.stringify(collapsedGroups));
          });
        }(btn, items, label));
        group.appendChild(btn);
        group.appendChild(items);
        nav.replaceChild(group, el);
      } else if (items) {
        items.appendChild(el);
      }
    }
  }
  initNavGroups();

  /* Ordered pager list from numbered tutorial links inside #nav */
  var orderedChapters = [], orderedSeen = {};
  (function () {
    var navLinks = nav.querySelectorAll('a[href^="#"]'), i;
    for (i = 0; i < navLinks.length; i++) {
      var id = navLinks[i].getAttribute('href').slice(1);
      var target = document.getElementById(id);
      if (!target || target.tagName !== 'ARTICLE' || orderedSeen[id]) continue;
      orderedSeen[id] = true;
      orderedChapters.push({id: id, title: target.getAttribute('data-title') || text(navLinks[i]).trim()});
    }
  }());

  /* Clipboard helper with per-button debounce and manual prompt fallback */
  function copyValue(button, value, label, idleText) {
    var fallbackText = idleText || button.getAttribute('data-idle-text') || '复制';
    button.setAttribute('data-idle-text', fallbackText);
    function manualCopy() { window.prompt('请复制下面的文字（Ctrl+C），然后关闭：', value); }
    function copied() {
      if (button._copyTimer) clearTimeout(button._copyTimer);
      button.textContent = fallbackText === '#' ? '✓' : '已复制';
      button.classList.add('copy-done');
      document.getElementById('copy-status').textContent = '已复制：' + (label || value);
      button._copyTimer = setTimeout(function () {
        button.textContent = fallbackText;
        button.classList.remove('copy-done');
        button._copyTimer = null;
      }, 1500);
    }
    if (navigator.clipboard && navigator.clipboard.writeText) {
      try { navigator.clipboard.writeText(value).then(copied, manualCopy); } catch (e) { manualCopy(); }
    } else manualCopy();
  }

  /* Reading history & back/top buttons */
  function readingPosition() {
    var state = historyReady ? history.state : null;
    return state && state.manualPath === location.pathname && state.hash === location.hash &&
      typeof state.depth === 'number' && state.depth >= 0 && isFinite(state.depth) &&
      typeof state.y === 'number' && state.y >= 0 && isFinite(state.y) ? state : null;
  }
  function updateBack() {
    backButton.disabled = !historyReady || depth === 0;
    backButton.title = !historyReady ? '浏览器限制手册历史，可使用浏览器返回' : (backButton.disabled ? '暂无上一处阅读位置' : '返回跳转前的阅读位置');
  }
  function updateTopButton() {
    topButton.hidden = (window.pageYOffset || 0) < 360;
  }
  function rememberPosition() {
    clearTimeout(scrollTimer);
    if (historyReady) {
      try { history.replaceState({manualPath: location.pathname, hash: location.hash, depth: depth, y: window.pageYOffset || 0}, '', location.href); }
      catch (e) { historyReady = false; }
    }
    updateBack();
  }
  try { if (historyReady && 'scrollRestoration' in history) history.scrollRestoration = 'manual'; } catch (e) { /* Ignore. */ }

  /* Lazy image loader */
  function loadImages(node) {
    var images = node.querySelectorAll('img[data-src]'), i;
    for (i = 0; i < images.length; i++) {
      if (!images[i].getAttribute('src')) images[i].setAttribute('src', images[i].getAttribute('data-src'));
    }
  }

  /* Section extraction excluding navigation & injected UI chrome */
  function cleanSectionText(sec) {
    var clone = sec.cloneNode(true);
    var strip = clone.querySelectorAll('.related, .toc-inline, .heading-anchor, .copy-code, .copy-block-btn, .table-filter');
    for (var i = strip.length - 1; i >= 0; i--) if (strip[i].parentNode) strip[i].parentNode.removeChild(strip[i]);
    return text(clone).replace(/\s+/g, ' ').trim();
  }
  var sections = document.querySelectorAll('article > section');
  for (var s = 0; s < sections.length; s++) {
    var sec = sections[s];
    var heading = sec.querySelector('h2,h3');
    var headingTitle = heading ? text(heading).replace(/\s+/g, ' ').trim() : sec.parentNode.getAttribute('data-title');
    var bodyText = cleanSectionText(sec);
    var kwRaw = (sec.getAttribute('data-search') || '').trim();
    var kwList = kwRaw ? kwRaw.split(/[\s\u3000]+/) : [];
    var codes = sec.querySelectorAll('code'), codeParts = [];
    for (var ci = 0; ci < codes.length; ci++) codeParts.push(text(codes[ci]));
    var codeText = codeParts.join(' ');
    index.push({
      id: sec.id,
      title: headingTitle,
      titleLow: headingTitle.toLowerCase(),
      titleCompact: compact(headingTitle),
      chapter: sec.parentNode.getAttribute('data-title'),
      body: bodyText,
      bodyLow: bodyText.toLowerCase(),
      kwLow: kwRaw.toLowerCase(),
      kwList: kwList,
      codeLow: codeText.toLowerCase(),
      joinedCompact: compact(headingTitle) + '\u0001' + compact(kwRaw) + '\u0001' + compact(bodyText)
    });
  }

  /* Append copyable anchor link button (#) to direct section h2 headings */
  for (var h = 0; h < sections.length; h++) {
    var secNode = sections[h];
    if (!secNode.id) continue;
    var h2 = secNode.querySelector(':scope > h2');
    if (!h2) continue;
    var anchorBtn = document.createElement('button');
    anchorBtn.type = 'button';
    anchorBtn.className = 'heading-anchor';
    anchorBtn.textContent = '#';
    anchorBtn.title = '复制本节链接';
    anchorBtn.setAttribute('aria-label', '复制小节链接：' + text(h2).trim());
    (function (btn, id, label) {
      btn.addEventListener('click', function () {
        var base = location.href.split('#')[0];
        copyValue(btn, base + '#' + id, label, '#');
      });
    }(anchorBtn, secNode.id, text(h2).trim()));
    h2.appendChild(anchorBtn);
  }

  /* Build copyable inline code links in #keynames / #parameters and explicit [data-copy] tokens */
  function addCopyEntry(targetNode, value, isLink) {
    var entry = document.createElement('span');
    var button = document.createElement('button');
    entry.className = 'copy-entry';
    if (isLink) {
      var name = targetNode.cloneNode(false), code = document.createElement('code');
      code.textContent = value;
      name.appendChild(code);
      entry.appendChild(name);
    } else {
      var plainCode = document.createElement('code');
      plainCode.textContent = value;
      entry.appendChild(plainCode);
    }
    button.type = 'button';
    button.className = 'copy-code';
    button.textContent = '复制';
    button.setAttribute('aria-label', '复制 ' + value);
    button.title = isLink ? '只复制文字，不跳转' : '复制文字';
    button.addEventListener('click', function () { copyValue(button, value, value, '复制'); });
    entry.appendChild(button);
    return entry;
  }
  var copyLinks = document.querySelectorAll('#keynames a, #parameters table a');
  for (var c = 0; c < copyLinks.length; c++) {
    var link = copyLinks[c];
    if (link.hasAttribute('data-no-copy') || link.children.length !== 1 || link.firstElementChild.tagName !== 'CODE') continue;
    if (link.firstElementChild.hasAttribute('data-no-copy')) continue;
    var values = text(link.firstElementChild).split('／'), fragment = document.createDocumentFragment();
    for (var v = 0; v < values.length; v++) {
      if (v) fragment.appendChild(document.createTextNode('／'));
      fragment.appendChild(addCopyEntry(link, values[v].trim(), true));
    }
    link.parentNode.replaceChild(fragment, link);
  }
  var explicitCopies = document.querySelectorAll('code[data-copy]');
  for (var ec = 0; ec < explicitCopies.length; ec++) {
    var codeEl = explicitCopies[ec];
    if (codeEl.parentNode && codeEl.parentNode.classList && codeEl.parentNode.classList.contains('copy-entry')) continue;
    var rawCopy = codeEl.getAttribute('data-copy') || text(codeEl);
    var copyVals = rawCopy.split('／'), frag = document.createDocumentFragment();
    for (var cv = 0; cv < copyVals.length; cv++) {
      if (cv) frag.appendChild(document.createTextNode('／'));
      frag.appendChild(addCopyEntry(codeEl, copyVals[cv].trim(), false));
    }
    codeEl.parentNode.replaceChild(frag, codeEl);
  }
  var copyBlockButtons = document.querySelectorAll('.copy-block-btn');
  for (var b = 0; b < copyBlockButtons.length; b++) {
    (function (button) {
      button.addEventListener('click', function () {
        var block = button.closest('.copy-block');
        if (!block) return;
        var source = block.querySelector('pre code, pre');
        if (!source) return;
        var titleNode = block.querySelector('.copy-block-title');
        copyValue(button, text(source), titleNode ? text(titleNode) : '代码或提示词', '复制');
      });
    }(copyBlockButtons[b]));
  }

  /* Lightweight accessible tabs (.tabs) */
  var tabContainers = document.querySelectorAll('.tabs');
  for (var tc = 0; tc < tabContainers.length; tc++) {
    (function (container) {
      var btns = Array.prototype.slice.call(container.querySelectorAll(':scope > .tab-list > .tab-btn'));
      var panels = Array.prototype.slice.call(container.querySelectorAll(':scope > .tab-panel'));
      function activate(idx, moveFocus) {
        for (var i = 0; i < btns.length; i++) {
          var on = i === idx;
          btns[i].setAttribute('aria-selected', on ? 'true' : 'false');
          btns[i].tabIndex = on ? 0 : -1;
          if (panels[i]) panels[i].hidden = !on;
        }
        if (moveFocus && btns[idx]) btns[idx].focus();
      }
      for (var i = 0; i < btns.length; i++) {
        (function (idx) {
          btns[idx].addEventListener('click', function () { activate(idx, false); });
          btns[idx].addEventListener('keydown', function (event) {
            if (event.key === 'ArrowRight') { event.preventDefault(); activate((idx + 1) % btns.length, true); }
            else if (event.key === 'ArrowLeft') { event.preventDefault(); activate((idx - 1 + btns.length) % btns.length, true); }
            else if (event.key === 'Home') { event.preventDefault(); activate(0, true); }
            else if (event.key === 'End') { event.preventDefault(); activate(btns.length - 1, true); }
          });
        }(i));
      }
      if (btns.length) activate(0, false);
    }(tabContainers[tc]));
  }

  /* In-chapter table filter for large reference articles */
  function attachTableFilter(article) {
    if (!FILTER_ARTICLES[article.id] || article.querySelector('.table-filter')) return;
    var rows = Array.prototype.slice.call(article.querySelectorAll('tbody tr'));
    if (rows.length < 6) return;
    var rowMeta = rows.map(function (tr) {
      var sec = tr.closest('section');
      var secTitle = sec ? text(sec.querySelector('h2')) : '';
      return {tr: tr, low: (text(tr) + ' ' + secTitle).toLowerCase(), compact: compact(text(tr) + secTitle)};
    });
    var bar = document.createElement('div');
    bar.className = 'table-filter';
    var inputId = 'filter-' + article.id;
    var label = document.createElement('label');
    label.setAttribute('for', inputId);
    label.textContent = '本页筛选';
    var input = document.createElement('input');
    input.id = inputId;
    input.type = 'search';
    input.autocomplete = 'off';
    input.placeholder = '输入关键词即时过滤表格行（空格分隔多词）';
    var countEl = document.createElement('span');
    countEl.className = 'table-filter-count';
    countEl.textContent = '共 ' + rows.length + ' 条';
    var clearBtn = document.createElement('button');
    clearBtn.type = 'button';
    clearBtn.className = 'table-filter-clear';
    clearBtn.textContent = '清除';
    clearBtn.hidden = true;
    var emptyEl = document.createElement('p');
    emptyEl.className = 'table-filter-empty';
    emptyEl.textContent = '当前页没有匹配的表格行，试试更短的关键词或使用左侧全册搜索。';
    emptyEl.hidden = true;
    bar.appendChild(label);
    bar.appendChild(input);
    bar.appendChild(countEl);
    bar.appendChild(clearBtn);
    var header = article.querySelector(':scope > header');
    if (header && header.parentNode) {
      header.insertAdjacentElement('afterend', bar);
      bar.insertAdjacentElement('afterend', emptyEl);
    }
    var tables = Array.prototype.slice.call(article.querySelectorAll('table'));
    function applyFilter() {
      var tokens = tokenize(input.value);
      clearBtn.hidden = !tokens.length;
      var shown = 0, i, j;
      for (i = 0; i < rowMeta.length; i++) {
        var ok = true;
        for (j = 0; j < tokens.length; j++) {
          if (rowMeta[i].low.indexOf(tokens[j]) < 0 && rowMeta[i].compact.indexOf(tokens[j]) < 0) { ok = false; break; }
        }
        rowMeta[i].tr.hidden = !ok;
        if (ok) shown++;
      }
      for (i = 0; i < tables.length; i++) {
        var anyVisible = !!tables[i].querySelector('tbody tr:not([hidden])');
        var wrap = tables[i].closest('.table-wrap') || tables[i];
        wrap.hidden = tokens.length > 0 && !anyVisible;
      }
      countEl.textContent = tokens.length ? ('显示 ' + shown + ' / ' + rows.length + ' 条') : ('共 ' + rows.length + ' 条');
      emptyEl.hidden = !(tokens.length && shown === 0);
    }
    input.addEventListener('input', applyFilter);
    input.addEventListener('keydown', function (event) {
      if (event.key === 'Escape' && input.value) { event.stopPropagation(); input.value = ''; applyFilter(); }
    });
    clearBtn.addEventListener('click', function () { input.value = ''; applyFilter(); input.focus(); });
  }

  /* Page-level Table of Contents (right sticky desktop + dynamically mounted inline narrow) */
  function syncInlineToc() {
    if (!currentArticle) return;
    var existing = currentArticle.querySelector(':scope > .toc-inline');
    if (!useInlineToc() || currentTocEntries.length < 2) {
      if (existing && existing.parentNode) existing.parentNode.removeChild(existing);
      return;
    }
    if (existing) return;
    var inlineDetails = document.createElement('details');
    inlineDetails.className = 'toc-inline';
    var inlineSummary = document.createElement('summary');
    inlineSummary.textContent = '本页目录（' + currentTocEntries.length + ' 节）';
    var inlineUl = document.createElement('ul');
    for (var i = 0; i < currentTocEntries.length; i++) {
      var ili = document.createElement('li'), ia = document.createElement('a');
      ia.href = '#' + currentTocEntries[i].id;
      ia.textContent = currentTocEntries[i].title;
      ia.addEventListener('click', function () { inlineDetails.open = false; });
      ili.appendChild(ia);
      inlineUl.appendChild(ili);
    }
    inlineDetails.appendChild(inlineSummary);
    inlineDetails.appendChild(inlineUl);
    var header = currentArticle.querySelector(':scope > header');
    if (header) header.insertAdjacentElement('afterend', inlineDetails);
  }
  if (inlineTocQuery) {
    if (inlineTocQuery.addEventListener) inlineTocQuery.addEventListener('change', syncInlineToc);
    else if (inlineTocQuery.addListener) inlineTocQuery.addListener(syncInlineToc);
  }
  function buildToc(article) {
    tocList.innerHTML = '';
    var oldInline = article.querySelector(':scope > .toc-inline');
    if (oldInline) oldInline.parentNode.removeChild(oldInline);
    var secs = article.querySelectorAll(':scope > section'), entries = [], i;
    for (i = 0; i < secs.length; i++) {
      var h2 = secs[i].querySelector(':scope > h2');
      if (!secs[i].id || !h2) continue;
      var label = '';
      for (var n = 0; n < h2.childNodes.length; n++) {
        if (h2.childNodes[n].nodeType === 1 && h2.childNodes[n].classList.contains('heading-anchor')) continue;
        label += text(h2.childNodes[n]);
      }
      label = label.replace(/\s+/g, ' ').trim();
      if (label) entries.push({id: secs[i].id, title: label});
    }
    currentTocEntries = entries;
    if (entries.length < 2) { tocAside.hidden = true; return; }
    tocAside.hidden = false;
    for (i = 0; i < entries.length; i++) {
      var li = document.createElement('li'), a = document.createElement('a');
      a.href = '#' + entries[i].id;
      a.textContent = entries[i].title;
      li.appendChild(a);
      tocList.appendChild(li);
    }
    syncInlineToc();
    updateTocActive();
  }
  function updateTocActive() {
    if (!currentArticle || tocAside.hidden) return;
    var links = tocList.querySelectorAll('a'), i, activeId = '';
    for (i = 0; i < links.length; i++) {
      var target = document.getElementById(links[i].getAttribute('href').slice(1));
      if (!target) continue;
      if (target.getBoundingClientRect().top <= 120) activeId = target.id;
    }
    if (!activeId && links.length) activeId = links[0].getAttribute('href').slice(1);
    for (i = 0; i < links.length; i++) {
      if (links[i].getAttribute('href') === '#' + activeId) links[i].setAttribute('aria-current', 'location');
      else links[i].removeAttribute('aria-current');
    }
  }

  /* Previous / Next chapter pager */
  function buildPager(article) {
    pager.innerHTML = '';
    var pos = -1, i;
    for (i = 0; i < orderedChapters.length; i++) {
      if (orderedChapters[i].id === article.id) { pos = i; break; }
    }
    if (pos < 0) { pager.hidden = true; return; }
    var prev = pos > 0 ? orderedChapters[pos - 1] : null;
    var next = pos < orderedChapters.length - 1 ? orderedChapters[pos + 1] : null;
    if (!prev && !next) { pager.hidden = true; return; }
    if (prev) {
      var pa = document.createElement('a');
      pa.href = '#' + prev.id;
      pa.className = 'pager-prev';
      pa.innerHTML = '<small>← 上一章</small><strong></strong>';
      pa.querySelector('strong').textContent = prev.title;
      pager.appendChild(pa);
    }
    if (next) {
      var na = document.createElement('a');
      na.href = '#' + next.id;
      na.className = 'pager-next';
      na.innerHTML = '<small>下一章 →</small><strong></strong>';
      na.querySelector('strong').textContent = next.title;
      pager.appendChild(na);
    }
    pager.hidden = false;
  }

  /* Open ancestor <details> / .tab-panel before scrolling to an anchor */
  function revealTarget(node) {
    var cur = node;
    while (cur && cur.tagName !== 'ARTICLE') {
      if (cur.tagName === 'DETAILS') cur.open = true;
      if (cur.classList && cur.classList.contains('tab-panel') && cur.hidden) {
        var container = cur.parentNode;
        var panels = Array.prototype.slice.call(container.querySelectorAll(':scope > .tab-panel'));
        var btns = Array.prototype.slice.call(container.querySelectorAll(':scope > .tab-list > .tab-btn'));
        var idx = panels.indexOf(cur);
        if (idx >= 0 && btns[idx]) btns[idx].click();
      }
      cur = cur.parentNode;
    }
  }
  function pulseTarget(node) {
    clearTimeout(jumpTimer);
    var prev = document.querySelector('.jump-highlight');
    if (prev) prev.classList.remove('jump-highlight');
    if (!node || node.tagName === 'ARTICLE') return;
    void node.offsetWidth;
    node.classList.add('jump-highlight');
    jumpTimer = setTimeout(function () { node.classList.remove('jump-highlight'); }, 1650);
  }

  /* Sidebar active state (supports exact nested section anchor links) */
  function highlightSidebar(targetId, articleId) {
    var links = sidebar.querySelectorAll('.quick-nav a, #nav a'), exact = null, fallback = null, i;
    for (i = 0; i < links.length; i++) {
      var href = links[i].getAttribute('href');
      links[i].removeAttribute('aria-current');
      if (href === '#' + targetId) exact = links[i];
      if (href === '#' + articleId && !fallback) fallback = links[i];
    }
    var chosen = exact || fallback;
    if (chosen) {
      chosen.setAttribute('aria-current', 'page');
      var groupItems = chosen.closest('.nav-group-items');
      if (groupItems && groupItems.hidden) {
        groupItems.hidden = false;
        var toggle = groupItems.parentNode.querySelector('.nav-group-toggle');
        if (toggle) {
          toggle.setAttribute('aria-expanded', 'true');
          delete collapsedGroups[toggle.getAttribute('data-group-key')];
        }
      }
      if (!nav.hidden && chosen.scrollIntoView) {
        try { chosen.scrollIntoView({block: 'nearest'}); } catch (e) { chosen.scrollIntoView(false); }
      }
    }
    return exact;
  }

  function route() {
    clearTimeout(scrollTimer);
    var saved = readingPosition();
    depth = saved ? saved.depth : (routed ? depth + 1 : 0);
    var id;
    try { id = decodeURIComponent(location.hash.slice(1)); } catch (e) { id = ''; }
    if (id === 'content') {
      var mainEl = document.getElementById('content');
      if (currentArticle) { mainEl.focus(); return; }
      id = 'quickstart';
    }
    var target = document.getElementById(id || 'quickstart'), article = target, i;
    while (article && article.tagName !== 'ARTICLE') article = article.parentNode;
    if (!article) { article = document.getElementById('quickstart'); target = article; }
    var switched = currentArticle !== article;
    currentArticle = article;
    for (i = 0; i < articles.length; i++) articles[i].hidden = articles[i] !== article;
    loadImages(article);
    if (switched) {
      attachTableFilter(article);
      buildToc(article);
      buildPager(article);
    }
    var exactLink = highlightSidebar(target.id, article.id);
    var chapterTitle = article.getAttribute('data-title');
    var displayTitle = (exactLink && target !== article) ? text(exactLink).trim() : chapterTitle;
    document.getElementById('location').textContent = displayTitle;
    document.title = displayTitle + ' · QKeyMapper 使用手册';
    revealTarget(target);
    if (saved) window.scrollTo(0, saved.y);
    else if (target !== article) { target.scrollIntoView(); pulseTarget(target); }
    else window.scrollTo(0, 0);
    updateTocActive();
    updateTopButton();
    routed = true;
    rememberPosition();
  }

  /* Safe DOM highlighter (never uses innerHTML on untrusted/search strings) */
  function appendHighlighted(parent, sourceText, tokens) {
    if (!tokens.length || !sourceText) { parent.appendChild(document.createTextNode(sourceText)); return; }
    var low = sourceText.toLowerCase(), cursor = 0;
    while (cursor < sourceText.length) {
      var bestPos = -1, bestLen = 0, i;
      for (i = 0; i < tokens.length; i++) {
        var pos = low.indexOf(tokens[i], cursor);
        if (pos >= 0 && (bestPos < 0 || pos < bestPos || (pos === bestPos && tokens[i].length > bestLen))) {
          bestPos = pos; bestLen = tokens[i].length;
        }
      }
      if (bestPos < 0) { parent.appendChild(document.createTextNode(sourceText.slice(cursor))); break; }
      if (bestPos > cursor) parent.appendChild(document.createTextNode(sourceText.slice(cursor, bestPos)));
      var mark = document.createElement('mark');
      mark.textContent = sourceText.slice(bestPos, bestPos + bestLen);
      parent.appendChild(mark);
      cursor = bestPos + bestLen;
    }
  }

  /* Instant multi-word AND ranked search (keeps query open on desktop for multi-hit checking) */
  function scoreItem(item, tokens, compactQuery) {
    var score = 0, matchedKws = [], i, k;
    if (item.titleCompact === compactQuery) score += 140;
    else if (item.titleCompact.indexOf(compactQuery) >= 0) score += 70;
    for (i = 0; i < tokens.length; i++) {
      var tk = tokens[i], hit = 0;
      if (item.titleLow.indexOf(tk) >= 0 || item.titleCompact.indexOf(tk) >= 0) hit += 35;
      if (item.kwLow.indexOf(tk) >= 0) {
        hit += 24;
        var addedForToken = 0;
        for (k = 0; k < item.kwList.length && matchedKws.length < 3 && addedForToken < 1; k++) {
          if (item.kwList[k].toLowerCase().indexOf(tk) >= 0 && matchedKws.indexOf(item.kwList[k]) < 0) {
            matchedKws.push(item.kwList[k]);
            addedForToken++;
          }
        }
      }
      if (item.codeLow.indexOf(tk) >= 0) hit += 16;
      if (item.bodyLow.indexOf(tk) >= 0) hit += 8;
      if (!hit && item.joinedCompact.indexOf(tk) >= 0) hit += 4;
      if (!hit) return null;
      score += hit;
    }
    return {item: item, score: score, matchedKws: matchedKws};
  }
  function setActiveResult(nextIdx) {
    var items = results.querySelectorAll('a'), i;
    if (!items.length) { activeResultIndex = -1; return; }
    activeResultIndex = (nextIdx + items.length) % items.length;
    for (i = 0; i < items.length; i++) items[i].classList.toggle('is-active', i === activeResultIndex);
    try { items[activeResultIndex].scrollIntoView({block: 'nearest'}); } catch (e) { /* Ignore. */ }
  }
  function clearSearch(focusInput) {
    search.value = '';
    runSearch();
    if (focusInput) search.focus();
  }
  function runSearch() {
    var raw = search.value, tokens = tokenize(raw), compactQuery = compact(raw);
    results.innerHTML = '';
    activeResultIndex = -1;
    searchClear.hidden = !raw;
    if (!tokens.length) {
      results.hidden = true;
      nav.hidden = false;
      status.textContent = '';
      if (currentArticle) highlightSidebar((location.hash || '').slice(1) || currentArticle.id, currentArticle.id);
      return;
    }
    results.hidden = false;
    nav.hidden = true;
    var matches = [], j, order;
    for (j = 0; j < index.length; j++) {
      var scored = scoreItem(index[j], tokens, compactQuery);
      if (scored) { scored.order = j; matches.push(scored); }
    }
    matches.sort(function (a, b) { return (b.score - a.score) || (a.order - b.order); });
    var meta = document.createElement('div');
    meta.className = 'search-meta';
    var summary = document.createElement('p');
    summary.textContent = matches.length ? ('找到 ' + matches.length + ' 处相关说明') : '没有找到。试试更短的词，或用空格分隔关键词（如“随机 延迟”）。';
    var backNavBtn = document.createElement('button');
    backNavBtn.type = 'button';
    backNavBtn.className = 'search-reset-link';
    backNavBtn.textContent = '返回目录';
    backNavBtn.addEventListener('click', function () { clearSearch(true); });
    meta.appendChild(summary);
    meta.appendChild(backNavBtn);
    results.appendChild(meta);
    var frag = document.createDocumentFragment();
    for (order = 0; order < matches.length; order++) {
      var m = matches[order], item = m.item;
      var link = document.createElement('a');
      link.href = '#' + item.id;
      var titleEl = document.createElement('strong');
      appendHighlighted(titleEl, item.title, tokens);
      var snippetEl = document.createElement('small');
      var bestPos = -1, ti;
      for (ti = 0; ti < tokens.length; ti++) {
        var p = item.bodyLow.indexOf(tokens[ti]);
        if (p >= 0 && (bestPos < 0 || p < bestPos)) bestPos = p;
      }
      var start = bestPos >= 0 ? Math.max(0, bestPos - 18) : 0;
      var slice = (start > 0 ? '…' : '') + item.body.slice(start, start + 82) + (start + 82 < item.body.length ? '…' : '');
      snippetEl.appendChild(document.createTextNode(item.chapter + ' · '));
      appendHighlighted(snippetEl, slice, tokens);
      link.appendChild(titleEl);
      link.appendChild(snippetEl);
      var missingInBody = false;
      for (ti = 0; ti < tokens.length; ti++) {
        if (item.bodyLow.indexOf(tokens[ti]) < 0 && item.titleLow.indexOf(tokens[ti]) < 0) { missingInBody = true; break; }
      }
      if (missingInBody && m.matchedKws.length) {
        var tagWrap = document.createElement('div');
        tagWrap.className = 'search-hit-tags';
        for (var mk = 0; mk < m.matchedKws.length; mk++) {
          var badge = document.createElement('span');
          badge.className = 'search-hit-tag';
          badge.textContent = '相关词：' + m.matchedKws[mk];
          tagWrap.appendChild(badge);
        }
        link.appendChild(tagWrap);
      }
      frag.appendChild(link);
    }
    results.appendChild(frag);
    status.textContent = summary.textContent;
  }
  search.addEventListener('input', runSearch);
  searchClear.addEventListener('click', function () { clearSearch(true); });
  search.addEventListener('keydown', function (event) {
    if (results.hidden) return;
    if (event.key === 'ArrowDown') { event.preventDefault(); setActiveResult(activeResultIndex + 1); }
    else if (event.key === 'ArrowUp') { event.preventDefault(); setActiveResult(activeResultIndex <= 0 ? results.querySelectorAll('a').length - 1 : activeResultIndex - 1); }
    else if (event.key === 'Enter' && activeResultIndex >= 0) {
      var activeLink = results.querySelectorAll('a')[activeResultIndex];
      if (activeLink) { event.preventDefault(); activeLink.click(); }
    }
  });
  results.addEventListener('click', function (event) {
    var node = event.target.closest('a');
    if (!node) return;
    var items = Array.prototype.slice.call(results.querySelectorAll('a'));
    var idx = items.indexOf(node);
    if (idx >= 0) setActiveResult(idx);
    if (isMobile()) closeDrawer(false);
  });
  sidebar.addEventListener('click', function (event) {
    if (event.target.closest('#nav a, .quick-nav a') && isMobile()) closeDrawer(false);
  });

  /* Lightbox viewer with backdrop click, double-click zoom, caption, and prev/next gallery */
  function showGalleryImage(idx) {
    if (!currentGallery.length) return;
    galleryIndex = Math.max(0, Math.min(currentGallery.length - 1, idx));
    var button = currentGallery[galleryIndex];
    var image = button.querySelector('img');
    if (!image) return;
    full.src = image.getAttribute('data-src') || image.getAttribute('src') || '';
    full.alt = image.alt || '';
    imageTitle.textContent = image.alt || '查看界面原图';
    viewport.className = 'lightbox-viewport';
    fitButton.textContent = '原尺寸';
    var fig = button.closest('figure');
    var cap = fig ? text(fig.querySelector('figcaption')).replace(/\s+/g, ' ').trim() : '';
    imageCaption.textContent = cap;
    imageCaption.hidden = !cap;
    var multi = currentGallery.length > 1;
    imageCounter.hidden = !multi;
    imagePrev.hidden = !multi;
    imageNext.hidden = !multi;
    if (multi) {
      imageCounter.textContent = (galleryIndex + 1) + ' / ' + currentGallery.length;
      imagePrev.disabled = galleryIndex === 0;
      imageNext.disabled = galleryIndex === currentGallery.length - 1;
    }
  }
  function toggleLightboxZoom() {
    var original = !viewport.classList.contains('original');
    viewport.className = original ? 'lightbox-viewport original' : 'lightbox-viewport';
    fitButton.textContent = original ? '适应窗口' : '原尺寸';
  }
  function closeImage() {
    lightbox.hidden = true;
    full.removeAttribute('src');
    document.body.style.overflow = '';
    if (previousFocus && previousFocus.focus) previousFocus.focus();
  }
  document.addEventListener('click', function (event) {
    var button = event.target.closest('button.image-button');
    if (!button) return;
    previousFocus = button;
    var scope = button.closest('article') || document;
    currentGallery = Array.prototype.slice.call(scope.querySelectorAll('button.image-button'));
    var idx = currentGallery.indexOf(button);
    showGalleryImage(idx >= 0 ? idx : 0);
    lightbox.hidden = false;
    document.body.style.overflow = 'hidden';
    closeButton.focus();
  });
  closeButton.addEventListener('click', closeImage);
  fitButton.addEventListener('click', toggleLightboxZoom);
  full.addEventListener('dblclick', toggleLightboxZoom);
  imagePrev.addEventListener('click', function () { showGalleryImage(galleryIndex - 1); });
  imageNext.addEventListener('click', function () { showGalleryImage(galleryIndex + 1); });
  viewport.addEventListener('click', function (event) { if (event.target === viewport) closeImage(); });

  /* Global keyboard shortcuts */
  function focusSearchBox() {
    if (isMobile()) openDrawer();
    search.focus();
    search.select();
  }
  document.addEventListener('keydown', function (event) {
    var key = event.key || event.keyCode;
    if ((key === 'k' || key === 'K') && (event.ctrlKey || event.metaKey) && !event.altKey) {
      event.preventDefault();
      focusSearchBox();
      return;
    }
    if (key === 'Escape' || key === 27) {
      if (!lightbox.hidden) closeImage();
      else if (docEl.classList.contains('nav-open')) closeDrawer(true);
      else if (search.value) clearSearch(false);
      return;
    }
    if (!lightbox.hidden) {
      if (key === 'ArrowLeft' && galleryIndex > 0) { event.preventDefault(); showGalleryImage(galleryIndex - 1); }
      else if (key === 'ArrowRight' && galleryIndex < currentGallery.length - 1) { event.preventDefault(); showGalleryImage(galleryIndex + 1); }
      else if (key === 'Tab' || key === 9) {
        var focusables = Array.prototype.slice.call(lightbox.querySelectorAll('button:not([hidden]):not(:disabled)'));
        if (focusables.length) {
          var first = focusables[0], last = focusables[focusables.length - 1];
          if (event.shiftKey && document.activeElement === first) { event.preventDefault(); last.focus(); }
          else if (!event.shiftKey && document.activeElement === last) { event.preventDefault(); first.focus(); }
        }
      }
      return;
    }
    if ((key === '/' || key === 191) && !event.ctrlKey && !event.altKey && !event.metaKey && !/INPUT|TEXTAREA|SELECT/.test(document.activeElement.tagName)) {
      event.preventDefault();
      focusSearchBox();
    }
  });

  /* Routing, scroll memory, ScrollSpy & printing */
  window.addEventListener('hashchange', route);
  window.addEventListener('popstate', route);
  document.addEventListener('click', function (event) {
    var node = event.target.closest('a');
    if (!node) return;
    var href = node.getAttribute('href') || '';
    if (href === '#content') { event.preventDefault(); document.getElementById('content').focus(); return; }
    if (href.charAt(0) === '#' && !event.ctrlKey && !event.metaKey && !event.shiftKey && !event.altKey) rememberPosition();
  }, true);
  window.addEventListener('scroll', function () {
    clearTimeout(scrollTimer);
    scrollTimer = setTimeout(rememberPosition, 150);
    clearTimeout(tocTimer);
    tocTimer = setTimeout(function () { updateTocActive(); updateTopButton(); }, 60);
  });
  backButton.addEventListener('click', function () { if (!backButton.disabled) { rememberPosition(); history.back(); } });
  topButton.addEventListener('click', function () { rememberPosition(); window.scrollTo(0, 0); updateTopButton(); });

  function preparePrint(all) {
    if (all) {
      printingAll = true;
      docEl.classList.add('print-all');
      for (var j = 0; j < articles.length; j++) loadImages(articles[j]);
    } else if (currentArticle) {
      loadImages(currentArticle);
    }
  }
  window.addEventListener('beforeprint', function () { preparePrint(printingAll); });
  window.addEventListener('afterprint', function () {
    printingAll = false;
    docEl.classList.remove('print-all');
  });
  if (printAllButton) {
    printAllButton.addEventListener('click', function () {
      if (isMobile()) closeDrawer(false);
      preparePrint(true);
      window.print();
    });
  }

  route();
}());
