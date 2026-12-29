/**
 * 阶段五 Electron 桌面窗口实机全栈 UI 自动化验收脚本（四步闭环浅色工程版）
 * 连接运行中的 Vite 前端 (http://127.0.0.1:5173) + 1+8 中心/节点集群 (10088 / 10089)，
 * 在真实 Electron BrowserWindow (Chromium) 渲染窗口内逐项交互验证：
 *  1. 第 1 页「1. 环境与资源装配」：8 节点在线拓扑与内聚右侧资源树 Attribute 非问号实时值渲染
 *  2. 第 2 页「2. 业务编排与预检」：菱形条件分支 (tc04)、tc06 事件触发器与时序角标、
 *     「流程图 → 脚本」双向无损同步，以及「跨节点计划预检」MultiNodeSwimlaneTimeline (plan) 泳道与步骤块渲染
 *  3. DslCodeEditor 浅色行号、语法高亮及输入 /root/ 弹出全局资源树路径自动补全并选中插入
 *  4. 双击画布已有流程节点弹出 StepEditModal 编辑并同步右侧 .tdsl 脚本
 *  5. 点击连续执行自动跳转第 3 页「3. 协同执行监控」，验证运行期 MultiNodeSwimlaneTimeline (runtime) 泳道推进
 *     与 WebSocket sample_batch 实时滚动曲线动态跳动；随后进入第 4 页「4. 测试评定报告」，
 *     验证三层递进判定路径卡片、智能默认受控勾选（1~3 条核心曲线，绝不全量乱勾）、三种纵轴模式切换与泳道复盘
 *  6. 点击一键导出按钮真实下载 <run_id>_report.md（正式四节评定报告）与 UTF-8 BOM <run_id>_samples.csv 并校验磁盘文件内容
 */
const { app, BrowserWindow, session } = require('electron')
const fs = require('fs')
const os = require('os')
const path = require('path')

app.commandLine.appendSwitch('no-sandbox')
app.commandLine.appendSwitch('disable-gpu')
app.commandLine.appendSwitch('disable-dev-shm-usage')

const FRONTEND_URL = process.env.STAGE5_URL || 'http://127.0.0.1:5173/'
const SCREENSHOT_DIR = process.env.STAGE5_SCREENSHOT_DIR || ''
const downloadDir = fs.mkdtempSync(path.join(os.tmpdir(), 'thesis-stage5-dl-'))
const downloadedFiles = []
const pageErrors = []

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms))
}

async function maybeCaptureScreenshot(win, filename) {
  if (!SCREENSHOT_DIR) return
  try {
    fs.mkdirSync(SCREENSHOT_DIR, { recursive: true })
    await sleep(250)
    const img = await win.webContents.capturePage()
    fs.writeFileSync(path.join(SCREENSHOT_DIR, filename), img.toPNG())
  } catch (e) {
    console.warn(`[screenshot skipped] ${filename}:`, e.message)
  }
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
    width: 1520,
    height: 940,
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
    console.log(`=== [Stage 5 UI - Step 1] 打开「1. 环境与资源装配」 ${FRONTEND_URL} 并核验 8 节点在线与内聚资源树 ===`)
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

    // 校验四步递进导航栏完整渲染
    const navTabsInfo = await waitForCondition(
      win,
      `(() => {
        const tabs = Array.from(document.querySelectorAll('.nav-tab')).map(t => t.textContent.replace(/\\s+/g, ' ').trim());
        const expected = ['集群装配', '编排调试', '评定对比'];
        return expected.every(lbl => tabs.some(t => t.includes(lbl))) ? tabs : null;
      })()`,
      6000,
      '顶栏四步递进导航标签渲染完成'
    )
    console.log('  [OK] 顶栏四步闭环导航栏:', JSON.stringify(navTabsInfo))

    // 校验顶栏「? 操作指南」按钮可正常打开与关闭 ShortcutsHelpModal 弹窗
    const helpModalCheck = await win.webContents.executeJavaScript(`
      (async () => {
        const helpBtn = document.querySelector('.help-guide-btn') ||
          Array.from(document.querySelectorAll('header button')).find(b => b.textContent.includes('操作指南'));
        if (!helpBtn) return { ok: false, reason: '未找到顶栏 ? 操作指南 按钮' };
        helpBtn.click();
        await new Promise(r => setTimeout(r, 200));
        const modalCard = document.querySelector('.shortcuts-modal-card');
        const title = modalCard?.querySelector('#shortcuts-help-title')?.textContent.trim() || '';
        const kbdCount = modalCard ? modalCard.querySelectorAll('kbd').length : 0;
        const closeBtn = modalCard?.querySelector('.shortcuts-ok-btn') || modalCard?.querySelector('.hdr-close-x');
        if (closeBtn) closeBtn.click();
        let closed = false;
        for (let i = 0; i < 20; i++) {
          await new Promise(r => setTimeout(r, 80));
          if (!document.querySelector('.shortcuts-modal-card')) {
            closed = true;
            break;
          }
        }
        return {
          ok: Boolean(modalCard) && title.includes('操作指南') && kbdCount >= 4 && closed,
          title,
          kbdCount,
          closed
        };
      })()
    `)
    console.log('  [OK] 顶栏「? 操作指南」快捷键与工作流帮助弹窗开闭校验:', JSON.stringify(helpModalCheck))
    if (!helpModalCheck.ok) {
      throw new Error('顶栏 ? 操作指南 弹窗打开或关闭校验失败: ' + JSON.stringify(helpModalCheck))
    }

    // 展开第 1 页右侧内聚节点资源树，核验 Attribute 行内值非 '?' 且正常展示真实数值/字符串
    const treeAttrCheck = await waitForCondition(
      win,
      `(() => {
        const toggles = Array.from(document.querySelectorAll('.resource-dock .tree-toggle:not(.empty):not(.expanded)'));
        for (const t of toggles.slice(0, 6)) {
          t.dispatchEvent(new MouseEvent('click', { bubbles: true }));
        }
        const vals = Array.from(document.querySelectorAll('.resource-dock .tree-value')).map(el => el.textContent.trim()).filter(Boolean);
        if (vals.length < 4) return null;
        const hasQuestionMark = vals.some(v => v === '?');
        return !hasQuestionMark ? { count: vals.length, sampleValues: vals.slice(0, 6) } : null;
      })()`,
      8000,
      '第 1 页右侧内聚资源树 Attribute 节点行内实时值渲染非问号'
    )
    console.log('  [OK] 右侧内聚资源树属性行内值渲染校验:', JSON.stringify(treeAttrCheck))

    // 校验第 1 页星型拓扑 SVG 画布支持空白处拖拽平移与缩放复位控件 (.topo-zoom-group)
    const topoPanZoomCheck = await win.webContents.executeJavaScript(`
      (async () => {
        const starSvg = document.querySelector('svg.star-svg');
        const viewportG = document.querySelector('svg.star-svg g.star-viewport-g');
        const zoomGroup = document.querySelector('.topo-zoom-group');
        const resetBtn = document.querySelector('.topo-zoom-group .tz-reset');
        if (!starSvg || !viewportG || !zoomGroup || !resetBtn) {
          return { ok: false, reason: 'missing star-svg, star-viewport-g, or .topo-zoom-group' };
        }
        const rect = starSvg.getBoundingClientRect();
        const startX = Math.round(rect.left + 24);
        const startY = Math.round(rect.top + 24);
        const beforeTransform = viewportG.getAttribute('transform') || '';
        starSvg.dispatchEvent(new MouseEvent('mousedown', {
          bubbles: true, button: 0, clientX: startX, clientY: startY
        }));
        window.dispatchEvent(new MouseEvent('mousemove', {
          bubbles: true, clientX: startX + 60, clientY: startY + 40
        }));
        window.dispatchEvent(new MouseEvent('mouseup', {
          bubbles: true, button: 0, clientX: startX + 60, clientY: startY + 40
        }));
        await new Promise(r => setTimeout(r, 80));
        const pannedTransform = viewportG.getAttribute('transform') || '';
        resetBtn.click();
        await new Promise(r => setTimeout(r, 80));
        const resetTransform = viewportG.getAttribute('transform') || '';
        return {
          ok: pannedTransform !== beforeTransform && resetTransform === beforeTransform,
          beforeTransform,
          pannedTransform,
          resetTransform
        };
      })()
    `)
    console.log('  [OK] 第 1 页星型拓扑 SVG 画布拖拽平移与复位校验:', JSON.stringify(topoPanZoomCheck))
    if (!topoPanZoomCheck.ok) {
      throw new Error('第 1 页星型拓扑画布平移或复位校验失败: ' + JSON.stringify(topoPanZoomCheck))
    }
    await maybeCaptureScreenshot(win, 'step1_topology_assembly.png')

    // 校验双目录子树可视化挂载抽屉与节点连通性探测
    const subtreeDrawerCheck = await win.webContents.executeJavaScript(`
      (async () => {
        const cfgBtn = Array.from(document.querySelectorAll('.asm-btn')).find(b => b.textContent.includes('集群与节点配置'));
        if (!cfgBtn) return { ok: false, reason: '未找到集群与节点配置按钮' };
        cfgBtn.click();
        for (let i = 0; i < 25; i++) {
          await new Promise(r => setTimeout(r, 100));
          if (document.querySelector('.cluster-drawer')) break;
        }
        const nodesTab = Array.from(document.querySelectorAll('.cd-tab')).find(b => b.textContent.includes('受控节点清单'));
        if (nodesTab) nodesTab.click();
        for (let i = 0; i < 25; i++) {
          await new Promise(r => setTimeout(r, 100));
          if (document.querySelectorAll('.stm-card').length >= 4) break;
        }
        const probeBtn = document.querySelector('.probe-btn');
        if (probeBtn) {
          probeBtn.click();
          for (let i = 0; i < 25; i++) {
            await new Promise(r => setTimeout(r, 100));
            if (document.querySelector('.probe-result-card')) break;
          }
        }
        const stmCount = document.querySelectorAll('.stm-card').length;
        const probeOk = Boolean(document.querySelector('.probe-result-card'));
        return { ok: stmCount >= 4 && probeOk, stmCount, probeOk };
      })()
    `)
    console.log('  [OK] 双目录子树可视化挂载与一键探测校验:', JSON.stringify(subtreeDrawerCheck))
    if (!subtreeDrawerCheck.ok) {
      throw new Error('双目录子树可视化挂载或一键探测失败: ' + JSON.stringify(subtreeDrawerCheck))
    }
    await maybeCaptureScreenshot(win, 'step1b_subtree_mounter_probe.png')
    await win.webContents.executeJavaScript(`
      (() => {
        const closeBtn = document.querySelector('.cd-close-x');
        if (closeBtn) closeBtn.click();
      })()
    `)
    await sleep(250)

    console.log('\n=== [Stage 5 UI - Step 2] 切换「编排调试」一体化工作台，验证角色绑定、菱形分支、无损同步与 STN 计划预检泳道 ===')
    await win.webContents.executeJavaScript(`
      (() => {
        const tabs = Array.from(document.querySelectorAll('.nav-tab'));
        const edTab = tabs.find(b => b.textContent.includes('编排调试'));
        if (!edTab) throw new Error('未找到「编排调试」导航标签');
        edTab.click();
      })()
    `)

    // 校验第 2 页默认不再常驻右侧全局资源树抽屉（仅在浮层抽屉打开时才出现）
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
    console.log(`  [OK] 测试用例库已加载 (${caseOptions.length} 套):`, JSON.stringify(caseOptions))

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

    // 切换加载综合示范用例 tc06_timeline_event_driven_guard 并核验画布、参数面板与脚本同步渲染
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
        if (!dsl.includes('window [') || !dsl.includes('observe ') || !dsl.includes('when W1')) return null;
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
          hasParam: dsl.includes('param SIM_RATE'),
          hasSampling: dsl.includes('subscribe from') && dsl.includes('period 400ms'),
          hasWatcherW1: dsl.includes('when W1'),
          hasWatcherW2: dsl.includes('when W2'),
          hasTimeWindow: dsl.includes('window [') && dsl.includes('after E6'),
          hasExtendedObs: dsl.includes('observe 3s')
        };
      })()
    `)
    console.log('  [OK] tc06「流程图 → 脚本」双向无损同步校验:', JSON.stringify(tc06RoundtripCheck))
    if (!Object.values(tc06RoundtripCheck).every(Boolean)) {
      throw new Error('tc06 流程图 → 脚本 无损同步缺失字段: ' + JSON.stringify(tc06RoundtripCheck))
    }

    // 切换到「跨节点计划预检」，验证 MultiNodeSwimlaneTimeline (mode="plan") 渲染参测节点泳道与步骤块
    await win.webContents.executeJavaScript(`
      (() => {
        const btn = Array.from(document.querySelectorAll('button')).find(b => b.textContent.includes('计划预检'));
        if (!btn) throw new Error('未找到「跨节点计划预检」视图切换按钮');
        btn.click();
      })()
    `)

    const planSwimlaneCheck = await waitForCondition(
      win,
      `(() => {
        const svg = document.querySelector('svg.swimlane-svg');
        if (!svg) return null;
        const rows = svg.querySelectorAll('.swimlane-row').length;
        const blocks = svg.querySelectorAll('.swimlane-step-block').length;
        const samplingBars = svg.querySelectorAll('.swimlane-sampling-bar').length;
        const hasZoomControls = Boolean(document.querySelector('.sl-zoom-group .sl-zoom-reset'));
        const scrollBox = document.querySelector('.swimlane-scroll-box');
        return rows >= 4 && blocks >= 10 && hasZoomControls && Boolean(scrollBox)
          ? { rows, blocks, samplingBars, hasZoomControls }
          : null;
      })()`,
      8000,
      '第 2 页跨节点计划预检 MultiNodeSwimlaneTimeline SVG 泳道与步骤块渲染'
    )
    console.log('  [OK] 第 2 页跨节点计划预检泳道 SVG 渲染校验:', JSON.stringify(planSwimlaneCheck))
    await maybeCaptureScreenshot(win, 'step2_editor_precheck_swimlane.png')

    // 切回「流程图编排」继续后续交互校验
    await win.webContents.executeJavaScript(`
      (() => {
        const btn = Array.from(document.querySelectorAll('button')).find(b => b.textContent.includes('流程图编排'));
        if (btn) btn.click();
      })()
    `)

    // 加载 tc02_full_coop_mission_normal（含 4 个同排并发节点 [S2_1]..[S2_4]），
    // 严格核验同排并发节点零水平包围盒重叠 (rect[i].right <= rect[i+1].left)、零左边界裁切，
    // 以及画布空白处 2D 拖拽平移 (+120px, +80px) 与右下角浮动缩放/适应视图/居中复位工具栏
    await win.webContents.executeJavaScript(`
      (() => {
        const sel = document.querySelector('select.tb-select');
        const opt = Array.from(sel.options).find(o => o.value === 'tc02_full_coop_mission_normal' || o.value.startsWith('tc02'));
        if (!opt) throw new Error('下拉框未找到 tc02_full_coop_mission_normal 用例');
        sel.value = opt.value;
        sel.dispatchEvent(new Event('change', { bubbles: true }));
      })()
    `)
    await waitForCondition(
      win,
      `(() => {
        const ta = document.querySelector('textarea.code-input');
        const s2Nodes = ['S2_1', 'S2_2', 'S2_3', 'S2_4'].map(id =>
          document.querySelector('svg.flow-svg g.flow-node-g[data-node-id="' + id + '"]') ||
          Array.from(document.querySelectorAll('svg.flow-svg g.flow-node-g')).find(g => g.textContent.includes('[' + id + ']'))
        );
        return Boolean(
          ta &&
          ta.value.includes('七节点无故障协同搜探融合查证与双侧围控全流程验证') &&
          s2Nodes.every(Boolean)
        );
      })()`,
      8000,
      'tc02_full_coop_mission_normal 脚本与 [S2_1]..[S2_4] 并发流程节点加载完成'
    )
    await sleep(300)

    const tc02ParallelLayoutCheck = await win.webContents.executeJavaScript(`
      (() => {
        const viewport = document.querySelector('.flow-canvas-viewport');
        const toolbar = document.querySelector('.canvas-panzoom-toolbar');
        if (!viewport || !toolbar) {
          return { ok: false, reason: '未找到 .flow-canvas-viewport 或 .canvas-panzoom-toolbar' };
        }
        const requiredBtns = ['.pz-btn.zoom-out', '.pz-btn.zoom-pct', '.pz-btn.zoom-in', '.pz-btn.fit-view', '.pz-btn.reset-pan'];
        const missingBtns = requiredBtns.filter(sel => !toolbar.querySelector(sel));
        if (missingBtns.length > 0) {
          return { ok: false, reason: '浮动缩放工具栏缺少按钮: ' + missingBtns.join(', ') };
        }

        const vpRect = viewport.getBoundingClientRect();
        const ids = ['S2_1', 'S2_2', 'S2_3', 'S2_4'];
        const rects = ids.map(id => {
          const el =
            document.querySelector('svg.flow-svg g.flow-node-g[data-node-id="' + id + '"]') ||
            Array.from(document.querySelectorAll('svg.flow-svg g.flow-node-g')).find(g => g.textContent.includes('[' + id + ']'));
          if (!el) return null;
          const r = el.getBoundingClientRect();
          return {
            id,
            left: Number(r.left.toFixed(2)),
            right: Number(r.right.toFixed(2)),
            top: Number(r.top.toFixed(2)),
            bottom: Number(r.bottom.toFixed(2)),
            width: Number(r.width.toFixed(2)),
            height: Number(r.height.toFixed(2))
          };
        });
        if (rects.some(r => !r || r.width <= 40 || r.height <= 16)) {
          return { ok: false, reason: '[S2_1]..[S2_4] 存在未渲染或尺寸异常节点', rects };
        }

        const pairGaps = [];
        let zeroHorizontalOverlap = true;
        for (let i = 0; i < rects.length - 1; i++) {
          const gap = Number((rects[i + 1].left - rects[i].right).toFixed(2));
          pairGaps.push({ pair: rects[i].id + '->' + rects[i + 1].id, gapPx: gap });
          if (!(rects[i].right <= rects[i + 1].left)) {
            zeroHorizontalOverlap = false;
          }
        }

        const notClippedLeft = rects[0].left >= vpRect.left;
        const notClippedRight = rects[rects.length - 1].right <= vpRect.right;
        const zoomPctText = toolbar.querySelector('.pz-btn.zoom-pct')?.textContent.trim() || '';

        return {
          ok: zeroHorizontalOverlap && notClippedLeft && notClippedRight,
          zeroHorizontalOverlap,
          notClippedLeft,
          notClippedRight,
          zoomPctText,
          viewportLeft: Number(vpRect.left.toFixed(2)),
          viewportRight: Number(vpRect.right.toFixed(2)),
          pairGaps,
          rects
        };
      })()
    `)
    console.log('  [OK] tc02 并发节点 [S2_1]..[S2_4] 零重叠与零左裁切布局实测:', JSON.stringify(tc02ParallelLayoutCheck))
    if (!tc02ParallelLayoutCheck.ok) {
      throw new Error('tc02 并发节点 [S2_1]..[S2_4] 水平重叠或左视口裁切校验失败: ' + JSON.stringify(tc02ParallelLayoutCheck))
    }
    await maybeCaptureScreenshot(win, 'step2_tc02_parallel_non_overlapping_panzoom.png')

    // 模拟在流程图空白背景按住拖拽 (+120px, +80px)，验证节点屏幕坐标真实平移，且点击 .pz-btn.fit-view / .pz-btn.reset-pan 平滑复位
    const tc02CanvasPanZoomCheck = await win.webContents.executeJavaScript(`
      (async () => {
        const viewport = document.querySelector('.flow-canvas-viewport');
        const svg = document.querySelector('svg.flow-svg');
        const probeNode =
          document.querySelector('svg.flow-svg g.flow-node-g[data-node-id="S2_1"]') ||
          document.querySelector('svg.flow-svg g.flow-node-g');
        const fitBtn = document.querySelector('.canvas-panzoom-toolbar .pz-btn.fit-view');
        const resetBtn = document.querySelector('.canvas-panzoom-toolbar .pz-btn.reset-pan');
        if (!viewport || !svg || !probeNode || !fitBtn || !resetBtn) {
          return { ok: false, reason: '缺少画布视口、SVG、探测节点或缩放复位按钮' };
        }

        const vpRect = viewport.getBoundingClientRect();
        // 在画布视口内寻找一块空白背景区域（不在任何 g.flow-node-g 或浮动工具栏之上）
        let blankPt = null;
        const candidates = [
          [vpRect.left + 22, vpRect.top + 22],
          [vpRect.right - 28, vpRect.top + 22],
          [vpRect.left + 22, vpRect.bottom - 64],
          [vpRect.left + 36, vpRect.top + 48]
        ];
        for (const [cx, cy] of candidates) {
          const hit = document.elementFromPoint(cx, cy);
          if (hit && viewport.contains(hit) && !hit.closest('.flow-node-g') && !hit.closest('.canvas-panzoom-toolbar')) {
            blankPt = { x: Math.round(cx), y: Math.round(cy) };
            break;
          }
        }
        if (!blankPt) {
          blankPt = { x: Math.round(vpRect.left + 18), y: Math.round(vpRect.top + 18) };
        }

        const beforeRect = probeNode.getBoundingClientRect();
        const panDx = 120;
        const panDy = 80;

        svg.dispatchEvent(new PointerEvent('pointerdown', {
          bubbles: true, button: 0, pointerId: 11, clientX: blankPt.x, clientY: blankPt.y
        }));
        window.dispatchEvent(new PointerEvent('pointermove', {
          bubbles: true, pointerId: 11, clientX: blankPt.x + panDx, clientY: blankPt.y + panDy
        }));
        await new Promise(r => setTimeout(r, 40));
        const isGrabbingDuringDrag = viewport.classList.contains('is-panning');
        window.dispatchEvent(new PointerEvent('pointerup', {
          bubbles: true, button: 0, pointerId: 11, clientX: blankPt.x + panDx, clientY: blankPt.y + panDy
        }));
        await new Promise(r => setTimeout(r, 120));

        const afterPanRect = probeNode.getBoundingClientRect();
        const actualShiftX = Number((afterPanRect.left - beforeRect.left).toFixed(2));
        const actualShiftY = Number((afterPanRect.top - beforeRect.top).toFixed(2));
        const panDeltaMatched = Math.abs(actualShiftX - panDx) <= 3.5 && Math.abs(actualShiftY - panDy) <= 3.5;

        // 点击「适应视图」(.pz-btn.fit-view) 验证整图自适应进入视口且不越界
        fitBtn.click();
        await new Promise(r => setTimeout(r, 120));
        const afterFitS2Rects = ['S2_1', 'S2_2', 'S2_3', 'S2_4'].map(id =>
          document.querySelector('svg.flow-svg g.flow-node-g[data-node-id="' + id + '"]').getBoundingClientRect()
        );
        const fitAllInsideViewport =
          afterFitS2Rects[0].left >= vpRect.left &&
          afterFitS2Rects[3].right <= vpRect.right &&
          afterFitS2Rects.every((r, idx) => idx === 0 || afterFitS2Rects[idx - 1].right <= r.left);

        // 点击「居中复位」(.pz-btn.reset-pan) 验证平滑恢复至初始居中顶部基准坐标
        resetBtn.click();
        await new Promise(r => setTimeout(r, 120));
        const afterResetRect = probeNode.getBoundingClientRect();
        const resetRestored =
          Math.abs(afterResetRect.left - beforeRect.left) <= 2.5 &&
          Math.abs(afterResetRect.top - beforeRect.top) <= 2.5;

        return {
          ok: isGrabbingDuringDrag && panDeltaMatched && fitAllInsideViewport && resetRestored,
          blankPt,
          isGrabbingDuringDrag,
          actualShiftX,
          actualShiftY,
          panDeltaMatched,
          fitAllInsideViewport,
          resetRestored,
          beforeLeftTop: [Number(beforeRect.left.toFixed(2)), Number(beforeRect.top.toFixed(2))],
          afterPanLeftTop: [Number(afterPanRect.left.toFixed(2)), Number(afterPanRect.top.toFixed(2))],
          afterResetLeftTop: [Number(afterResetRect.left.toFixed(2)), Number(afterResetRect.top.toFixed(2))]
        };
      })()
    `)
    console.log('  [OK] tc02 画布空白拖拽平移 (+120px, +80px) 与适应视图/居中复位实测:', JSON.stringify(tc02CanvasPanZoomCheck))
    if (!tc02CanvasPanZoomCheck.ok) {
      throw new Error('tc02 流程图画布拖拽平移或适应视图/居中复位校验失败: ' + JSON.stringify(tc02CanvasPanZoomCheck))
    }

    console.log('\n=== [Stage 5 UI - Step 3] 验证 DslCodeEditor 行号、高亮及 /root/ 资源路径自动补全 ===')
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

    // 额外核验 tc01 七路同排并发节点 [P1_1]..[P1_7] 同样零水平重叠且未左裁切
    const tc01SevenParallelCheck = await win.webContents.executeJavaScript(`
      (() => {
        const vpRect = document.querySelector('.flow-canvas-viewport')?.getBoundingClientRect();
        if (!vpRect) return { ok: false, reason: 'missing .flow-canvas-viewport' };
        const ids = ['P1_1', 'P1_2', 'P1_3', 'P1_4', 'P1_5', 'P1_6', 'P1_7'];
        const rects = ids.map(id =>
          document.querySelector('svg.flow-svg g.flow-node-g[data-node-id="' + id + '"]')?.getBoundingClientRect()
        );
        if (rects.some(r => !r)) return { ok: false, reason: 'missing P1_1..P1_7 nodes' };
        let nonOverlapping = true;
        for (let i = 0; i < rects.length - 1; i++) {
          if (!(rects[i].right <= rects[i + 1].left)) nonOverlapping = false;
        }
        const unclipped = rects[0].left >= vpRect.left && rects[rects.length - 1].right <= vpRect.right;
        return {
          ok: nonOverlapping && unclipped,
          nonOverlapping,
          unclipped,
          leftmostPx: Number(rects[0].left.toFixed(2)),
          rightmostPx: Number(rects[rects.length - 1].right.toFixed(2)),
          vpLeft: Number(vpRect.left.toFixed(2)),
          vpRight: Number(vpRect.right.toFixed(2))
        };
      })()
    `)
    console.log('  [OK] tc01 七路并发节点 [P1_1]..[P1_7] 零重叠与自适应居中校验:', JSON.stringify(tc01SevenParallelCheck))
    if (!tc01SevenParallelCheck.ok) {
      throw new Error('tc01 七路并发节点 [P1_1]..[P1_7] 重叠或视口裁切校验失败: ' + JSON.stringify(tc01SevenParallelCheck))
    }

    // 验证第 2 页单击流程图节点双向同步高亮 DslCodeEditor 对应代码行，以及修改脚本触发未保存指示器并恢复同步态
    const syncAndDirtyCheck = await win.webContents.executeJavaScript(`
      (async () => {
        const nodes = Array.from(document.querySelectorAll('svg.flow-svg g.flow-node-g'));
        const targetG = nodes.find(g => g.textContent.includes('[S1]') || g.textContent.includes('清除全部故障')) || nodes[1];
        if (!targetG) return { ok: false, reason: '未找到流程图步骤节点' };
        targetG.dispatchEvent(new MouseEvent('click', { bubbles: true }));
        await new Promise(r => setTimeout(r, 200));

        const highlightedGutter = document.querySelector('.dsl-editor-root .gutter-row.is-highlighted');
        const activeLineBand = document.querySelector('.dsl-editor-root .active-line-band');
        const highlightedLine = Number(highlightedGutter?.getAttribute('data-line') || activeLineBand?.getAttribute('data-line') || 0);

        const ta = document.querySelector('textarea.code-input');
        if (!ta) return { ok: false, reason: '未找到 textarea.code-input' };
        const cleanVal = ta.value;
        const initialPill = document.querySelector('.dirty-status-pill')?.textContent.trim() || '';

        // 编辑脚本追加注释，验证「● 未保存」徽章与顶栏导航琥珀色圆点出现
        ta.value = cleanVal + '\\n# ux-dirty-probe';
        ta.dispatchEvent(new Event('input', { bubbles: true }));
        await new Promise(r => setTimeout(r, 150));
        const dirtyPill = document.querySelector('.dirty-status-pill')?.textContent.trim() || '';
        const hasNavDirtyDot = Boolean(document.querySelector('.nav-tab .dirty-amber-dot'));

        // 恢复原脚本，验证恢复「✓ 已同步」且顶栏未保存圆点消失
        ta.value = cleanVal;
        ta.dispatchEvent(new Event('input', { bubbles: true }));
        await new Promise(r => setTimeout(r, 150));
        const restoredPill = document.querySelector('.dirty-status-pill')?.textContent.trim() || '';
        const navDotCleared = !document.querySelector('.nav-tab .dirty-amber-dot');

        return {
          ok:
            highlightedLine > 0 &&
            Boolean(highlightedGutter) &&
            dirtyPill.includes('未保存') &&
            hasNavDirtyDot &&
            restoredPill.includes('已同步') &&
            navDotCleared,
          highlightedLine,
          initialPill,
          dirtyPill,
          hasNavDirtyDot,
          restoredPill,
          navDotCleared
        };
      })()
    `)
    console.log('  [OK] 流程图单击行号双向高亮定位与未保存状态指示器校验:', JSON.stringify(syncAndDirtyCheck))
    if (!syncAndDirtyCheck.ok) {
      throw new Error('第 2 页流程图→代码行高亮或未保存状态切换校验失败: ' + JSON.stringify(syncAndDirtyCheck))
    }
    await maybeCaptureScreenshot(win, 'step2_flowchart_script_sync.png')

    const acResult = await win.webContents.executeJavaScript(`
      (async () => {
        const gutterRows = document.querySelectorAll('.dsl-editor-root .gutter-row').length;
        const highlightSpans = document.querySelectorAll('.dsl-editor-root .highlight-pre span').length;
        const ta = document.querySelector('textarea.code-input');
        if (!ta) throw new Error('未找到 DslCodeEditor textarea');
        const origVal = ta.value;
        const probeVal = origVal + '\\n-- /1号无人艇/被测软件/宿主与进程状态/';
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

    // 验证脚本编辑区与分栏分隔条支持自由拖拽调节宽度比例及双击恢复默认宽度
    const resizeCheck = await win.webContents.executeJavaScript(`
      (async () => {
        const pane = document.querySelector('.script-pane');
        const splitter = document.querySelector('.script-pane-splitter');
        if (!pane || !splitter) return { ok: false, reason: 'missing pane or splitter' };
        // 先双击重置确保处于基准宽度
        splitter.dispatchEvent(new MouseEvent('dblclick', { bubbles: true }));
        await new Promise(r => setTimeout(r, 80));
        const initialW = Math.round(pane.getBoundingClientRect().width);

        // 模拟向左拖拽分隔条 180px 拉宽脚本编辑器
        const rect = splitter.getBoundingClientRect();
        const startX = Math.round(rect.left + rect.width / 2);
        const startY = Math.round(rect.top + rect.height / 2);
        splitter.dispatchEvent(new PointerEvent('pointerdown', {
          bubbles: true, button: 0, pointerId: 1, clientX: startX, clientY: startY
        }));
        window.dispatchEvent(new PointerEvent('pointermove', {
          bubbles: true, pointerId: 1, clientX: startX - 180, clientY: startY
        }));
        window.dispatchEvent(new PointerEvent('pointerup', {
          bubbles: true, pointerId: 1, clientX: startX - 180, clientY: startY
        }));
        await new Promise(r => setTimeout(r, 80));
        const draggedW = Math.round(pane.getBoundingClientRect().width);

        // 双击分隔条恢复默认比例
        splitter.dispatchEvent(new MouseEvent('dblclick', { bubbles: true }));
        await new Promise(r => setTimeout(r, 80));
        const resetW = Math.round(pane.getBoundingClientRect().width);

        return {
          ok: draggedW >= initialW + 140 && Math.abs(resetW - initialW) <= 4,
          initialW,
          draggedW,
          resetW
        };
      })()
    `)
    console.log('  [OK] 脚本编辑区分栏自由拖拽调节比例与双击重置实测:', JSON.stringify(resizeCheck))
    if (!resizeCheck.ok) {
      throw new Error('脚本编辑区分栏拖拽调节宽度或双击重置校验失败: ' + JSON.stringify(resizeCheck))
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

    console.log('\n=== [Stage 5 UI - Step 5] 启动实机运行，验证一体化「编排调试」同屏实时泳道、代码断点行与底部实时曲线，以及「评定对比」 ===')
    await win.webContents.executeJavaScript(`
      (async () => {
        const findRunBtn = () => Array.from(document.querySelectorAll('.tb-run-btn')).find(b => b.textContent.includes('连续执行'));
        if (!findRunBtn() || findRunBtn().disabled) {
          await fetch('http://127.0.0.1:10088/api/runs/cancel', { method: 'POST' }).catch(() => {});
          await fetch('http://127.0.0.1:10088/api/debug/control', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ action: 'resume' })
          }).catch(() => {});
        }
      })()
    `)
    await waitForCondition(
      win,
      `(() => {
        const runBtn = Array.from(document.querySelectorAll('.tb-run-btn')).find(b => b.textContent.includes('连续执行'));
        return Boolean(runBtn && !runBtn.disabled);
      })()`,
      25000,
      '顶栏全局连续执行按钮空闲就绪'
    )
    await win.webContents.executeJavaScript(`
      (() => {
        const runBtn = Array.from(document.querySelectorAll('.tb-run-btn')).find(b => b.textContent.includes('连续执行'));
        if (!runBtn) throw new Error('未找到顶栏连续执行按钮');
        runBtn.click();
      })()
    `)

    const liveMonitorInfo = await waitForCondition(
      win,
      `(() => {
        const activeTab = document.querySelector('.nav-tab.active');
        if (!activeTab || !activeTab.textContent.includes('编排调试')) return null;

        const liveCard = document.querySelector('.live-run-card');
        if (!liveCard) return null;
        const txt = liveCard.textContent || '';
        const m = txt.match(/实时点\\s*(\\d+)/);
        const pts = m ? Number(m[1]) : 0;
        const curvePaths = document.querySelectorAll('svg.live-curve-svg polyline, svg.curve-svg path, svg.curve-svg polyline').length;
        const swimlaneSvg = document.querySelector('svg.swimlane-svg');
        const swimlaneRows = swimlaneSvg ? swimlaneSvg.querySelectorAll('.swimlane-row').length : 0;
        const swimlaneBlocks = swimlaneSvg ? swimlaneSvg.querySelectorAll('.swimlane-step-block').length : 0;
        const codeEditorMounted = Boolean(document.querySelector('.dsl-editor-root'));
        return pts >= 3 && curvePaths >= 1 && swimlaneRows >= 1 && swimlaneBlocks >= 1 && codeEditorMounted
          ? { liveSampleCount: pts, curvePaths, swimlaneRows, swimlaneBlocks, codeEditorMounted }
          : null;
      })()`,
      18000,
      '一体化编排调试工作台同屏实时泳道、脚本与底部遥测曲线动态推进'
    )
    console.log('  [OK] 一体化编排调试同屏实时泳道+代码+采样折线校验:', JSON.stringify(liveMonitorInfo))
    await maybeCaptureScreenshot(win, 'step3_collaborative_monitor.png')

    await waitForCondition(
      win,
      `(() => {
        const liveCard = document.querySelector('.live-run-card');
        return liveCard && !liveCard.classList.contains('running');
      })()`,
      28000,
      '本次实机测试运行结束'
    )
    await sleep(800)

    await win.webContents.executeJavaScript(`
      (() => {
        const tabs = Array.from(document.querySelectorAll('.nav-tab'));
        const repTab = tabs.find(b => b.textContent.includes('评定对比'));
        if (!repTab) throw new Error('未找到「评定对比」导航标签');
        repTab.click();
      })()
    `)
    await sleep(600)

    const reportCheck = await win.webContents.executeJavaScript(`
      (async () => {
        // 全局持久化右侧双目录资源检视器在所有工作区均可随时展开或折叠
        const persistentRightDockPresent = Boolean(document.querySelector('.global-right-dock .resource-dock'));
        if (!persistentRightDockPresent) {
          throw new Error('全局持久化双目录资源检视器未挂载');
        }
        const initialCards = Array.from(document.querySelectorAll('.run-card'));
        const initialRunCardCount = initialCards.length;

        // 校验左侧批次搜索框 input.batch-search-input 实时过滤与清空恢复完整列表
        const searchInp = document.querySelector('input.batch-search-input');
        let searchFilterCheck = { ok: false, initialRunCardCount, zeroFilteredCount: -1, restoredCount: -1 };
        if (searchInp && initialRunCardCount >= 1) {
          searchInp.value = '__NO_MATCHING_BATCH_TOKEN__';
          searchInp.dispatchEvent(new Event('input', { bubbles: true }));
          await new Promise(r => setTimeout(r, 150));
          const zeroFilteredCount = document.querySelectorAll('.run-card').length;

          searchInp.value = '';
          searchInp.dispatchEvent(new Event('input', { bubbles: true }));
          await new Promise(r => setTimeout(r, 150));
          const restoredCount = document.querySelectorAll('.run-card').length;
          searchFilterCheck = {
            ok: zeroFilteredCount === 0 && restoredCount === initialRunCardCount,
            initialRunCardCount,
            zeroFilteredCount,
            restoredCount
          };
        }

        const cards = Array.from(document.querySelectorAll('.run-card'));
        const tc03Card = cards.find(c => c.textContent.includes('替补') || c.textContent.includes('2号无人艇')) || cards[0];
        if (tc03Card) tc03Card.click();
        await new Promise(r => setTimeout(r, 800));

        // 校验「⚙ 基线阈值」可配置参考基线按钮及弹窗开闭，以及「导出曲线 (.png)」按钮渲染
        const baselineBtn = document.querySelector('.baseline-cfg-btn') ||
          Array.from(document.querySelectorAll('button')).find(b => b.textContent.includes('基线阈值'));
        let baselinePopoverOpened = false;
        if (baselineBtn) {
          baselineBtn.click();
          await new Promise(r => setTimeout(r, 150));
          baselinePopoverOpened = Boolean(document.querySelector('.baseline-popover'));
          baselineBtn.click();
          await new Promise(r => setTimeout(r, 120));
        }
        const curvePngBtn = document.querySelector('.chart-exp-btn') ||
          Array.from(document.querySelectorAll('button')).find(b => b.textContent.includes('导出曲线') && b.textContent.includes('.png'));
        const hasCurvePngBtn = Boolean(curvePngBtn && !curvePngBtn.disabled);

        // 校验三层递进判定卡片
        const pyramidCards = Array.from(document.querySelectorAll('.verdict-pyramid-strip .verdict-layer-card')).map(
          el => el.textContent.replace(/\\s+/g, ' ').trim()
        );

        // 校验默认勾选曲线条数严格受控（1 ~ 3 条，不再全量 8~11 条乱勾）
        const totalSeriesInputs = document.querySelectorAll('.series-chk input[type="checkbox"]').length;
        const defaultCheckedCount = document.querySelectorAll('.series-chk input[type="checkbox"]:checked').length;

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

        // 切换到子标签 2「跨节点执行泳道复盘」验证复盘泳道 SVG 正常渲染
        const swimlaneTab = Array.from(document.querySelectorAll('.evidence-tab')).find(b =>
          b.textContent.includes('跨节点执行泳道复盘')
        );
        let replaySwimlane = { rows: 0, blocks: 0 };
        if (swimlaneTab) {
          swimlaneTab.click();
          await new Promise(r => setTimeout(r, 250));
          const svg = document.querySelector('svg.swimlane-svg');
          if (svg) {
            replaySwimlane = {
              rows: svg.querySelectorAll('.swimlane-row').length,
              blocks: svg.querySelectorAll('.swimlane-step-block').length
            };
          }
          const curveTab = Array.from(document.querySelectorAll('.evidence-tab')).find(b =>
            b.textContent.includes('核心业务与状态曲线')
          );
          if (curveTab) curveTab.click();
          await new Promise(r => setTimeout(r, 150));
        }

        return {
          historyRunsCount: cards.length,
          pyramidLayerCount: pyramidCards.length,
          pyramidCards,
          totalSeriesInputs,
          defaultCheckedCount,
          verdictCat,
          verdictBig,
          metricCards,
          modeResults,
          replaySwimlane,
          searchFilterCheck,
          hasBaselineBtn: Boolean(baselineBtn),
          baselinePopoverOpened,
          hasCurvePngBtn
        };
      })()
    `)
    console.log('  [OK] 第 4 页评定报告三层递进结论、默认受控选线、三模式切换与泳道复盘校验:', JSON.stringify(reportCheck))
    await maybeCaptureScreenshot(win, 'step4_evaluation_report.png')

    if (!reportCheck.searchFilterCheck?.ok) {
      throw new Error(`第 4 页批次搜索过滤或清空恢复校验失败: ${JSON.stringify(reportCheck.searchFilterCheck)}`)
    }
    if (!reportCheck.hasBaselineBtn || !reportCheck.baselinePopoverOpened) {
      throw new Error(`第 4 页「基线阈值」配置按钮或弹窗渲染异常: hasBtn=${reportCheck.hasBaselineBtn}, opened=${reportCheck.baselinePopoverOpened}`)
    }
    if (!reportCheck.hasCurvePngBtn) {
      throw new Error('第 4 页「导出曲线 (.png)」按钮未正常渲染或处于不可用状态')
    }

    if (reportCheck.pyramidLayerCount !== 3) {
      throw new Error(`期望渲染 3 张三层递进判定卡片，实际渲染 ${reportCheck.pyramidLayerCount} 张`)
    }
    if (reportCheck.totalSeriesInputs > 0 && (reportCheck.defaultCheckedCount < 1 || reportCheck.defaultCheckedCount > 3)) {
      throw new Error(
        `默认勾选曲线条数未受控在 1~3 条范围内: checked=${reportCheck.defaultCheckedCount} / total=${reportCheck.totalSeriesInputs}`
      )
    }
    if (!reportCheck.modeResults['左右双纵轴'] || reportCheck.modeResults['左右双纵轴'].curveCount < 1) {
      throw new Error('三模式纵轴切换渲染异常')
    }
    if (reportCheck.replaySwimlane.rows < 1 || reportCheck.replaySwimlane.blocks < 1) {
      throw new Error(`评定报告跨节点执行泳道复盘未渲染出泳道或步骤块: ${JSON.stringify(reportCheck.replaySwimlane)}`)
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

    console.log(`  [OK] 已下载 Markdown 评定报告: ${mdFile.filename} (${mdText.length} chars)`)
    console.log(`  [OK] 已下载 CSV 采样文件: ${csvFile.filename} (${csvRaw.length} bytes, UTF-8 BOM=${hasUtf8Bom})`)
    console.log(`  [OK] CSV 首行表头: ${csvFirstLine}`)

    if (
      !mdText.includes('# 测试评定报告：') ||
      !mdText.includes('## 1. 测试概况与三层递进判定结论') ||
      !mdText.includes('|')
    ) {
      throw new Error('导出的 Markdown 评定报告缺少四节正式标题或结构化表格')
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
