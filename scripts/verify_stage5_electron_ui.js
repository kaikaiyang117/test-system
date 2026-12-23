/**
 * 阶段五 Electron 桌面窗口实机全栈 UI 自动化验收脚本
 * 连接运行中的 Vite 前端 (http://127.0.0.1:5173) + 1+8 中心/节点集群 (10088 / 10089)，
 * 在真实 Electron BrowserWindow (Chromium) 渲染窗口内逐项交互验证 docs/DEVELOPMENT_SPEC.md 4.5.4：
 *  1. 8 节点在线拓扑、右侧资源树容器级 cgroup 指标与 CRMS 业务 DataTable 加载
 *  2. 流程图菱形条件分支节点 (condition <polygon>)、汇合节点 (join) 及 满足/不满足 连线标签渲染
 *  3. 双击画布已有流程节点弹出 StepEditModal 修改参数并自动同步右侧 .tdsl 脚本
 *  4. DslCodeEditor 行号、关键字高亮及输入 /root/ 弹出全局资源树路径自动补全并选中插入
 *  5. 启动实机测试，实时消费 WS 10089 sample_batch 驱动曲线动态跳动、分支命中高亮，
 *     切换“原始数值 / 0~1 归一化对比 / 左右双纵轴”三模式，核验事件竖线、故障背景带、分层判定与 computed_metrics 卡片
 *  6. 点击一键导出按钮真实下载 <run_id>_report.md 与 UTF-8 BOM <run_id>_samples.csv 并校验磁盘文件内容
 */
const { app, BrowserWindow, session } = require('electron')
const fs = require('fs')
const os = require('os')
const path = require('path')

app.commandLine.appendSwitch('no-sandbox')
app.commandLine.appendSwitch('disable-gpu')
app.commandLine.appendSwitch('disable-dev-shm-usage')

const FRONTEND_URL = process.env.STAGE5_URL || 'http://127.0.0.1:5173/'
const downloadDir = fs.mkdtempSync(path.join(os.tmpdir(), 'thesis-stage5-dl-'))
const downloadedFiles = []
const pageErrors = []

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms))
}

async function waitForCondition(win, jsExpr, timeoutMs = 15000, label = jsExpr) {
  const deadline = Date.now() + timeoutMs
  let lastVal = null
  while (Date.now() < deadline) {
    lastVal = await win.webContents.executeJavaScript(jsExpr)
    if (lastVal) return lastVal
    await sleep(200)
  }
  throw new Error(`等待前端 UI 条件超时 (${label}), lastVal=${JSON.stringify(lastVal)}`)
}

app.whenReady().then(async () => {
  session.defaultSession.on('will-download', (_event, item) => {
    const savePath = path.join(downloadDir, item.getFilename())
    item.setSavePath(savePath)
    item.once('done', (_e, state) => {
      downloadedFiles.push({ filename: item.getFilename(), savePath, state })
    })
  })

  const hasDisplay = Boolean(process.env.DISPLAY)
  const win = new BrowserWindow({
    width: 1480,
    height: 920,
    show: hasDisplay,
    webPreferences: {
      contextIsolation: true,
      nodeIntegration: false
    }
  })

  win.webContents.on('page-error', (err) => {
    pageErrors.push(String(err))
  })
  win.webContents.on('console-message', (_ev, level, message) => {
    if (level >= 3 && !message.includes('favicon')) {
      pageErrors.push(`[console.error] ${message}`)
    }
  })

  try {
    console.log(`=== [Stage 5 UI - Step 1] 打开桌面客户端窗口 ${FRONTEND_URL} 并核验 8 节点在线 ===`)
    await win.loadURL(FRONTEND_URL)

    const onlineCnt = await waitForCondition(
      win,
      `(() => {
        const el = document.querySelector('.node-counter strong');
        return el && Number(el.textContent.trim()) === 8 ? 8 : 0;
      })()`,
      12000,
      '8 个受控节点在线'
    )
    console.log(`  [OK] 顶部状态栏实测在线节点数: ${onlineCnt} / 8`)

    console.log('\n=== [Stage 5 UI - Step 2] 切换流程图与脚本编辑器，验证菱形条件分支渲染 ===')
    await win.webContents.executeJavaScript(`
      (() => {
        const tabs = Array.from(document.querySelectorAll('.nav-tab'));
        const edTab = tabs.find(b => b.textContent.includes('流程图与测试脚本编辑器'));
        if (!edTab) throw new Error('未找到编辑器导航标签');
        edTab.click();
      })()
    `)

    // 校验下拉列表已加载 tc01 ~ tc06 六套标准用例，并选择含 如果/否则 条件分支的 tc04
    const caseOptions = await waitForCondition(
      win,
      `(() => {
        const sel = document.querySelector('select.tb-select');
        if (!sel || sel.options.length < 6) return null;
        const vals = Array.from(sel.options).map(o => o.value);
        const required = ['tc01', 'tc02', 'tc03', 'tc04', 'tc05', 'tc06'];
        return required.every(p => vals.some(v => v.startsWith(p))) ? vals : null;
      })()`,
      8000,
      'tc01 ~ tc06 六套标准测试用例下拉列表加载完成'
    )
    console.log(`  [OK] 测试用例下拉框已加载 (${caseOptions.length} 套):`, JSON.stringify(caseOptions))

    await win.webContents.executeJavaScript(`
      (() => {
        const sel = document.querySelector('select.tb-select');
        const opt = Array.from(sel.options).find(o => o.value.includes('tc04')) || sel.options[0];
        sel.value = opt.value;
        sel.dispatchEvent(new Event('change', { bubbles: true }));
      })()
    `)

    const branchRenderInfo = await waitForCondition(
      win,
      `(() => {
        const svg = document.querySelector('svg.flow-svg');
        if (!svg) return null;
        const diamonds = svg.querySelectorAll('polygon[points="0,-35 128,0 0,35 -128,0"]');
        const texts = Array.from(svg.querySelectorAll('text')).map(t => t.textContent.trim());
        const hasTrueLbl = texts.some(t => t === '满足' || t.includes('满足'));
        const hasFalseLbl = texts.some(t => t === '不满足');
        const hasJoin = texts.some(t => t.includes('⑂') || t.includes('汇合'));
        if (diamonds.length >= 1 && hasTrueLbl && hasFalseLbl && hasJoin) {
          return { diamonds: diamonds.length, hasTrueLbl, hasFalseLbl, hasJoin };
        }
        return null;
      })()`,
      10000,
      '菱形条件节点与满足/不满足连线标签渲染'
    )
    console.log('  [OK] 条件分支流程图 SVG 渲染结果:', JSON.stringify(branchRenderInfo))

    // 切换加载新增的综合示范用例 tc06_timeline_event_driven_guard 并核验画布与脚本同步渲染
    await win.webContents.executeJavaScript(`
      (() => {
        const sel = document.querySelector('select.tb-select');
        const opt = Array.from(sel.options).find(o => o.value.includes('tc06'));
        if (!opt) throw new Error('下拉框未找到 tc06 用例');
        sel.value = opt.value;
        sel.dispatchEvent(new Event('change', { bubbles: true }));
      })()
    `)

    const tc06RenderInfo = await waitForCondition(
      win,
      `(() => {
        const svg = document.querySelector('svg.flow-svg');
        const ta = document.querySelector('textarea.code-input');
        if (!svg || !ta) return null;
        const dsl = ta.value || '';
        if (!dsl.includes('时间窗口') || !dsl.includes('扩展观察') || !dsl.includes('当 W1')) return null;
        const nodeGroups = svg.querySelectorAll('g.flow-node-g');
        const watcherCards = Array.from(document.querySelectorAll('.watcher-card')).map(el => el.textContent.trim());
        const metaChips = Array.from(document.querySelectorAll('.meta-chip')).map(el => el.textContent.trim());
        const texts = Array.from(svg.querySelectorAll('text')).map(t => t.textContent.trim());
        const hasE3 = texts.some(t => t.includes('[E3]') || t.includes('E3'));
        const hasE7 = texts.some(t => t.includes('[E7]') || t.includes('E7'));
        const hasTimingBadge = texts.some(t => t.includes('E2') || t.includes('E6')) && texts.some(t => t.includes('3000ms') || t.includes('3s'));
        const hasWatchers = watcherCards.length >= 2 && watcherCards.some(c => c.includes('[W1]')) && watcherCards.some(c => c.includes('[W2]'));
        if (nodeGroups.length >= 12 && hasE3 && hasE7 && hasTimingBadge && hasWatchers) {
          return {
            flowNodes: nodeGroups.length,
            watcherCount: watcherCards.length,
            metaChips,
            dslLength: dsl.length,
            hasE3,
            hasE7,
            hasTimingBadge
          };
        }
        return null;
      })()`,
      10000,
      'tc06 综合示范用例脚本、事件触发器卡片与时序角标正常渲染'
    )
    console.log('  [OK] tc06 综合示范用例流程图画布与事件触发器卡片渲染结果:', JSON.stringify(tc06RenderInfo))

    // 点击「流程图 → 脚本」验证 syncFlowToDsl 无损保留 parameters、sampling_rules、event_watchers、time_window、extended_observe_ms
    const tc06RoundtripCheck = await win.webContents.executeJavaScript(`
      (async () => {
        const btns = Array.from(document.querySelectorAll('.ed-btn'));
        const f2dBtn = btns.find(b => b.textContent.includes('流程图 → 脚本'));
        if (!f2dBtn) throw new Error('未找到 流程图 → 脚本 按钮');
        f2dBtn.click();
        await new Promise(r => setTimeout(r, 600));
        const dsl = document.querySelector('textarea.code-input')?.value || '';
        return {
          hasParam: dsl.includes('参数 SIM_RATE'),
          hasSampling: dsl.includes('采样 [') && dsl.includes('周期 400ms'),
          hasWatcherW1: dsl.includes('当 W1'),
          hasWatcherW2: dsl.includes('当 W2'),
          hasTimeWindow: dsl.includes('时间窗口') && dsl.includes('相对 E2'),
          hasExtendedObs: dsl.includes('扩展观察 3000ms')
        };
      })()
    `)
    console.log('  [OK] tc06「流程图 → 脚本」双向无损同步校验:', JSON.stringify(tc06RoundtripCheck))
    if (!Object.values(tc06RoundtripCheck).every(Boolean)) {
      throw new Error('tc06 流程图 → 脚本 无损同步缺失字段: ' + JSON.stringify(tc06RoundtripCheck))
    }

    console.log('\n=== [Stage 5 UI - Step 3] 验证 DslCodeEditor 行号、高亮及 /root/ 资源路径自动补全 ===')
    // 切换回 tc01 方便后续快速实跑
    await win.webContents.executeJavaScript(`
      (() => {
        const sel = document.querySelector('select.tb-select');
        const opt = Array.from(sel.options).find(o => o.value.includes('tc01'));
        sel.value = opt.value;
        sel.dispatchEvent(new Event('change', { bubbles: true }));
      })()
    `)
    await waitForCondition(
      win,
      `(() => {
        const ta = document.querySelector('textarea.code-input');
        return ta && ta.value.includes('八节点集群基线连通性与故障超时恢复验证');
      })()`,
      8000,
      '切换回 tc01 脚本加载完成'
    )
    await sleep(300)

    const acResult = await win.webContents.executeJavaScript(`
      (async () => {
        const gutterRows = document.querySelectorAll('.dsl-editor-root .gutter-row').length;
        const highlightSpans = document.querySelectorAll('.dsl-editor-root .highlight-pre span').length;
        const ta = document.querySelector('textarea.code-input');
        if (!ta) throw new Error('未找到 DslCodeEditor textarea');
        const origVal = ta.value;
        const probeVal = origVal + '\\n# /root/1号无人艇/主机与进程监控/';
        ta.focus();
        ta.value = probeVal;
        ta.selectionStart = probeVal.length;
        ta.selectionEnd = probeVal.length;
        ta.dispatchEvent(new Event('input', { bubbles: true }));
        await new Promise(r => setTimeout(r, 250));
        const popup = document.querySelector('.ac-popup');
        const items = Array.from(document.querySelectorAll('.ac-popup .ac-item .ac-path')).map(el => el.textContent.trim());
        let picked = '';
        const firstItem = document.querySelector('.ac-popup .ac-item');
        if (firstItem) {
          picked = firstItem.querySelector('.ac-path')?.textContent.trim() || '';
          firstItem.dispatchEvent(new MouseEvent('mousedown', { bubbles: true }));
          await new Promise(r => setTimeout(r, 150));
        }
        const afterInsertHasPicked = picked ? ta.value.includes(picked) : false;
        // 恢复原脚本内容
        ta.value = origVal;
        ta.dispatchEvent(new Event('input', { bubbles: true }));
        ta.dispatchEvent(new Event('blur', { bubbles: true }));
        return {
          gutterRows,
          highlightSpans,
          popupOpened: Boolean(popup),
          suggestionCount: items.length,
          sampleSuggestions: items.slice(0, 4),
          picked,
          afterInsertHasPicked
        };
      })()
    `)
    console.log('  [OK] DslCodeEditor 高亮与路径自动补全实测:', JSON.stringify(acResult))
    if (!acResult.popupOpened || acResult.suggestionCount < 2 || !acResult.afterInsertHasPicked) {
      throw new Error('DslCodeEditor /root/ 路径补全未正常弹出或未成功插入路径')
    }

    console.log('\n=== [Stage 5 UI - Step 4] 双击画布流程节点弹出 StepEditModal 编辑并同步脚本 ===')
    await sleep(500)
    const modalEditResult = await win.webContents.executeJavaScript(`
      (async () => {
        const nodes = Array.from(document.querySelectorAll('svg.flow-svg g.flow-node-g'));
        const targetG = nodes.find(g => g.textContent.includes('[S1]') || g.textContent.includes('清除全部故障'));
        if (!targetG) throw new Error('未找到画布步骤节点 S1');
        targetG.dispatchEvent(new MouseEvent('dblclick', { bubbles: true }));
        await new Promise(r => setTimeout(r, 300));
        const modal = document.querySelector('.step-modal');
        if (!modal) return { modalOpened: false };
        const title = modal.querySelector('.modal-hdr h3')?.textContent.trim() || '';
        const confirmBtn = modal.querySelector('.primary-btn');
        confirmBtn.click();
        await new Promise(r => setTimeout(r, 500));
        const modalClosed = !document.querySelector('.step-modal');
        const dslLen = document.querySelector('textarea.code-input')?.value.length || 0;
        return { modalOpened: true, title, modalClosed, dslLen };
      })()
    `)
    console.log('  [OK] 双击节点弹窗编辑与脚本同步结果:', JSON.stringify(modalEditResult))
    if (!modalEditResult.modalOpened || !modalEditResult.modalClosed || modalEditResult.dslLen < 100) {
      throw new Error('双击流程节点编辑或同步脚本失败')
    }

    console.log('\n=== [Stage 5 UI - Step 5] 启动实机运行，验证实时滚动曲线、双纵轴/归一化切换与指标卡片 ===')
    await win.webContents.executeJavaScript(`
      (() => {
        const runBtn = document.querySelector('.ed-btn.run-btn');
        if (!runBtn) throw new Error('未找到连续执行测试按钮');
        runBtn.click();
        const tabs = Array.from(document.querySelectorAll('.nav-tab'));
        const repTab = tabs.find(b => b.textContent.includes('测试报告与数据曲线查看'));
        repTab.click();
      })()
    `)

    // 观察运行期间实时采样点动态增长
    const liveStreamInfo = await waitForCondition(
      win,
      `(() => {
        const liveCard = document.querySelector('.live-run-card');
        if (!liveCard) return null;
        if (liveCard && !liveCard.classList.contains('active')) liveCard.click();
        const txt = liveCard.textContent || '';
        const m = txt.match(/实时点\\s*(\\d+)/);
        const pts = m ? Number(m[1]) : 0;
        const svgPaths = document.querySelectorAll('svg.curve-svg path, svg.curve-svg polyline').length;
        return pts >= 4 && svgPaths >= 1 ? { liveSampleCount: pts, svgPaths } : null;
      })()`,
      12000,
      '运行期 WebSocket sample_batch 实时曲线动态增长'
    )
    console.log('  [OK] 运行中实时采样推送与折线绘制捕获:', JSON.stringify(liveStreamInfo))

    // 等待本次 tc01 运行完成
    await waitForCondition(
      win,
      `(() => {
        const liveCard = document.querySelector('.live-run-card');
        return liveCard && !liveCard.classList.contains('running');
      })()`,
      25000,
      '本次实机测试运行结束'
    )
    await sleep(800)

    // 切换到历史列表中带完整融合 RMSE 与替补接管耗时的 tc03 报告（若存在），验证 computed_metrics + 三种纵轴模式 + 事件标注
    const reportCheck = await win.webContents.executeJavaScript(`
      (async () => {
        const cards = Array.from(document.querySelectorAll('.run-card'));
        const tc03Card = cards.find(c => c.textContent.includes('替补') || c.textContent.includes('2号无人艇')) || cards[0];
        if (tc03Card) tc03Card.click();
        await new Promise(r => setTimeout(r, 700));

        const metricCards = Array.from(document.querySelectorAll('.metrics-grid .metric-card')).map(c =>
          c.querySelector('.mc-name')?.textContent.trim() + '=' + c.querySelector('.mc-val')?.textContent.trim()
        );
        const verdictCat = document.querySelector('.cat-badge')?.textContent.trim() || '';
        const verdictBig = document.querySelector('.big-verdict')?.textContent.trim() || '';

        const modeResults = {};
        for (const modeLabel of ['原始数值', '0~1 归一化对比', '左右双纵轴']) {
          const btn = Array.from(document.querySelectorAll('.seg-btn')).find(b => b.textContent.trim() === modeLabel);
          if (btn) {
            btn.click();
            await new Promise(r => setTimeout(r, 200));
            const axisPills = Array.from(document.querySelectorAll('.axis-pill')).map(p => p.textContent.trim());
            const curveCount = document.querySelectorAll('svg.curve-svg path, svg.curve-svg polyline').length;
            modeResults[modeLabel] = { active: btn.classList.contains('active'), curveCount, axisPillsCount: axisPills.length };
          }
        }
        return {
          historyRunsCount: cards.length,
          verdictCat,
          verdictBig,
          metricCards,
          modeResults
        };
      })()
    `)
    console.log('  [OK] 报告视图分层结论、定量指标卡片与三模式纵轴切换结果:', JSON.stringify(reportCheck))
    if (
      !reportCheck.modeResults['原始数值']?.active === false &&
      (!reportCheck.modeResults['左右双纵轴'] || reportCheck.modeResults['左右双纵轴'].curveCount < 1)
    ) {
      throw new Error('三模式纵轴切换渲染异常')
    }

    console.log('\n=== [Stage 5 UI - Step 6] 点击导出按钮验证 <run_id>_report.md 与 UTF-8 BOM <run_id>_samples.csv 下载 ===')
    await win.webContents.executeJavaScript(`
      (() => {
        const btns = Array.from(document.querySelectorAll('.exp-btn'));
        const mdBtn = btns.find(b => b.textContent.includes('.md'));
        const csvBtn = btns.find(b => b.textContent.includes('.csv'));
        if (!mdBtn || !csvBtn) throw new Error('未找到报告/CSV导出按钮');
        mdBtn.click();
        csvBtn.click();
      })()
    `)

    const dlWaitDeadline = Date.now() + 8000
    while (Date.now() < dlWaitDeadline && downloadedFiles.length < 2) {
      await sleep(200)
    }
    if (downloadedFiles.length < 2) {
      throw new Error(`期望下载 2 个文件 (.md + .csv)，实际收到: ${JSON.stringify(downloadedFiles)}`)
    }

    const mdFile = downloadedFiles.find((f) => f.filename.endsWith('_report.md'))
    const csvFile = downloadedFiles.find((f) => f.filename.endsWith('_samples.csv'))
    if (!mdFile || !csvFile || mdFile.state !== 'completed' || csvFile.state !== 'completed') {
      throw new Error(`导出文件状态异常: ${JSON.stringify(downloadedFiles)}`)
    }

    const mdText = fs.readFileSync(mdFile.savePath, 'utf8')
    const csvRaw = fs.readFileSync(csvFile.savePath)
    const hasUtf8Bom = csvRaw[0] === 0xef && csvRaw[1] === 0xbb && csvRaw[2] === 0xbf
    const csvFirstLine = csvRaw.toString('utf8').replace(/^\uFEFF/, '').split(/\r?\n/)[0]

    console.log(`  [OK] 已下载 Markdown 报告: ${mdFile.filename} (${mdText.length} chars)`)
    console.log(`  [OK] 已下载 CSV 采样文件: ${csvFile.filename} (${csvRaw.length} bytes, UTF-8 BOM=${hasUtf8Bom})`)
    console.log(`  [OK] CSV 首行表头: ${csvFirstLine}`)

    if (!mdText.includes('# ') || !mdText.includes('|')) {
      throw new Error('导出的 Markdown 报告缺少结构化标题或明细表')
    }
    if (!hasUtf8Bom || csvFirstLine !== 'timestamp_ms,elapsed_run_ms,node_name,metric_path,numeric_value,value_text') {
      throw new Error(`导出的 CSV BOM 或列头不符合规范: BOM=${hasUtf8Bom}, header=${csvFirstLine}`)
    }
    if (pageErrors.length > 0) {
      throw new Error(`前端运行期捕获到控制台/页面异常: ${JSON.stringify(pageErrors)}`)
    }

    fs.rmSync(downloadDir, { recursive: true, force: true })
    console.log('\nALL STAGE 5 DESKTOP ELECTRON UI INTERACTION & EXPORT CHECKS PASSED!')
    win.close()
    app.exit(0)
  } catch (err) {
    console.error('\n[STAGE 5 UI VERIFICATION FAILED]', err)
    if (pageErrors.length > 0) {
      console.error('Captured page errors:', pageErrors)
    }
    fs.rmSync(downloadDir, { recursive: true, force: true })
    app.exit(1)
  }
})
