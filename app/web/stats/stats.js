/* Reverse1999Local — independent live statistics window (extension S).
 *
 * Authority: the host posts complete stats_snapshot messages. This page only
 * replaces its table from statistics.rows; it never consumes battle events and
 * never accumulates values locally.
 */
(() => {
  "use strict";

  const $ = (id) => document.getElementById(id);
  const dom = {};
  const state = {
    matchId: null,
    revision: -1,
    rows: [],
    entities: new Map(),
    expanded: new Set(),
    snapshotCount: 0,
    sameRevisionReplacements: 0,
    renderCount: 0,
    lastRejected: null,
    lastMessageAt: null,
    lastSnapshot: null,
    lastStatus: "waiting",
  };

  function esc(value) {
    return String(value ?? "").replace(/[&<>"']/g, (ch) => ({
      "&": "&amp;",
      "<": "&lt;",
      ">": "&gt;",
      '"': "&quot;",
      "'": "&#39;",
    }[ch]));
  }

  function clone(value) {
    return value === undefined ? undefined : JSON.parse(JSON.stringify(value));
  }

  function formatNumber(value) {
    const number = Number(value);
    if (!Number.isFinite(number)) return "0";
    return new Intl.NumberFormat("zh-CN").format(Math.floor(number));
  }

  function categoryLabel(category) {
    if (category === "stableGenesis") return "稳态本源（对敌扣血）";
    if (category === "reality") return "现实";
    if (category === "genesis") return "本源";
    if (category === "mental") return "精神";
    if (category === null || category === undefined || category === "") return "未知";
    return String(category);
  }

  function statusText(entity) {
    if (!entity) return "";
    const tags = [];
    if (entity.dead) tags.push("阵亡");
    if (entity.isSub || entity.listType === "sub") tags.push("替补");
    if (!tags.length) tags.push("在场");
    return tags.join(" · ");
  }

  function reject(code, detail = "", message = null) {
    state.lastRejected = {
      code,
      detail: String(detail || ""),
      matchId: message && typeof message.matchId === "string" ? message.matchId : null,
      revision: message && Number.isFinite(Number(message.revision)) ? Number(message.revision) : null,
      at: Date.now(),
    };
    state.lastStatus = "rejected";
    updateFooter();
    renderStatusPills();
    return { accepted: false, reason: code };
  }

  function updateFooter() {
    if (!dom.snapshotInfo) return;
    if (state.snapshotCount === 0) {
      dom.snapshotInfo.textContent = "尚未收到快照";
    } else {
      const time = state.lastMessageAt ? new Date(state.lastMessageAt).toLocaleTimeString("zh-CN", { hour12: false }) : "—";
      dom.snapshotInfo.textContent = `快照 #${state.snapshotCount} · 场次 ${state.matchId} · revision ${state.revision} · 最近 ${time}`;
    }
    if (dom.rejectInfo) {
      if (state.lastRejected) {
        dom.rejectInfo.hidden = false;
        dom.rejectInfo.textContent = `已拒收 ${state.lastRejected.code}${state.lastRejected.detail ? `：${state.lastRejected.detail}` : ""}`;
      } else {
        dom.rejectInfo.hidden = true;
        dom.rejectInfo.textContent = "";
      }
    }
  }

  function renderStatusPills() {
    if (dom.connectionPill) {
      dom.connectionPill.textContent = state.snapshotCount > 0 ? "已连接 · 实时" : "等待宿主";
      dom.connectionPill.className = `pill ${state.snapshotCount > 0 ? "live" : "pending"}`;
    }
    if (dom.matchPill) dom.matchPill.textContent = `场次 ${state.matchId || "—"}`;
    if (dom.revisionPill) dom.revisionPill.textContent = `revision ${state.revision >= 0 ? state.revision : "—"}`;
  }

  function rowMeta(row) {
    const entityId = String(row.entityId ?? "");
    const meta = state.entities.get(entityId) || {};
    const label = meta.label || meta.characterId || entityId || "未知实体";
    const team = meta.team || "";
    const teamLabel = team === "ally" ? "我方" : team === "enemy" ? "敌方" : "未知阵营";
    return { entityId, meta, label, team, teamLabel };
  }

  function renderCategoryPanel(row, meta) {
    const categories = Array.isArray(row.damageDealtByCategory)
      ? row.damageDealtByCategory.filter((item) => item && typeof item === "object")
      : [];
    const total = Number(row.damageDealt) || 0;
    const absorbed = Number(row.damageDealtAbsorbed) || 0;
    const excess = Number(row.damageDealtExcess) || 0;
    const grossSum = categories.reduce((sum, item) => sum + (Number(item.gross) || 0), 0);
    const chips = categories.map((item) => {
      const raw = item.category;
      const rawText = raw === null || raw === undefined || raw === "" ? "(empty)" : String(raw);
      const label = categoryLabel(raw);
      return `<span class="category-chip" title="原始 category: ${esc(rawText)}">
        <span>${esc(label)}</span><strong>${esc(formatNumber(item.gross))}</strong>
      </span>`;
    }).join("");
    return `<tr class="category-row" data-category-for="${esc(meta.entityId)}">
      <td colspan="6">
        <div class="category-panel">
          <div class="category-head">
            <span class="category-title">造成伤害分类 · ${esc(meta.label)}</span>
            <span class="category-meta">分类 gross 合计 ${esc(formatNumber(grossSum))} / 总伤害 ${esc(formatNumber(total))} · 吸收 ${esc(formatNumber(absorbed))} · 溢出 ${esc(formatNumber(excess))}</span>
          </div>
          <div class="category-list">${chips || '<span class="category-empty">damageDealtByCategory 为空：该实体没有已分类的伤害明细。</span>'}</div>
        </div>
      </td>
    </tr>`;
  }

  function renderTable() {
    if (!dom.statsBody) return;
    state.renderCount += 1;
    const html = [];
    for (const row of state.rows) {
      if (!row || typeof row !== "object" || typeof row.entityId !== "string") continue;
      const meta = rowMeta(row);
      const expanded = state.expanded.has(meta.entityId);
      const damageDealt = Number(row.damageDealt) || 0;
      const damageTaken = Number(row.damageTaken) || 0;
      const healingDone = Number(row.healingDone) || 0;
      const dead = Boolean(meta.meta.dead);
      const isSub = Boolean(meta.meta.isSub || meta.meta.listType === "sub");
      const statusBadges = [];
      if (dead) statusBadges.push('<span class="status-badge dead">阵亡</span>');
      if (isSub) statusBadges.push('<span class="status-badge sub">替补</span>');
      if (!dead && !isSub) statusBadges.push('<span class="status-badge alive">在场</span>');
      const position = Number(meta.meta.position);
      const avatarClass = meta.team === "enemy" ? "enemy" : "";
      const teamClass = meta.team === "ally" ? "ally" : meta.team === "enemy" ? "enemy" : "unknown";
      const zero = (value) => (Number(value) === 0 ? " zero" : "");
      html.push(`<tr class="entity-row" data-entity-id="${esc(meta.entityId)}">
        <td>
          <div class="entity-cell">
            <span class="entity-avatar ${avatarClass}">${esc(Array.from(meta.label)[0] || "?")}</span>
            <span>
              <span class="entity-name">${esc(meta.label)}</span>
              <span class="entity-id">entityId ${esc(meta.entityId)}${meta.meta.characterId ? ` · ${esc(meta.meta.characterId)}` : ""}</span>
            </span>
          </div>
        </td>
        <td>
          <div class="team-line"><span class="team-badge ${teamClass}">${esc(meta.teamLabel)}</span><span class="position-text">${Number.isFinite(position) ? `#${position}` : "—"}</span></div>
        </td>
        <td><div class="status-line">${statusBadges.join("")}</div></td>
        <td class="num">
          <button class="damage-toggle" type="button" data-toggle-damage="${esc(meta.entityId)}" aria-expanded="${expanded ? "true" : "false"}" title="点击展开 damageDealtByCategory">
            <span class="stat-number damage${zero(damageDealt)}">${esc(formatNumber(damageDealt))}</span><span class="chevron" aria-hidden="true">▾</span>
          </button>
        </td>
        <td class="num"><span class="stat-number taken${zero(damageTaken)}">${esc(formatNumber(damageTaken))}</span></td>
        <td class="num"><span class="stat-number heal${zero(healingDone)}" title="healingDoneExcess=${esc(formatNumber(row.healingDoneExcess))}">${esc(formatNumber(healingDone))}</span></td>
      </tr>`);
      if (expanded) html.push(renderCategoryPanel(row, meta));
    }
    dom.statsBody.innerHTML = html.join("");
    if (dom.rowCount) dom.rowCount.textContent = `${state.rows.length} 个实体`;
    if (dom.tableWrap) dom.tableWrap.hidden = false;
    if (dom.emptyState) dom.emptyState.hidden = true;
  }

  function acceptSnapshot(message) {
    if (!message || typeof message !== "object") return reject("INVALID_MESSAGE");
    if (message.protocol !== 1 || message.type !== "stats_snapshot") return reject("UNSUPPORTED_MESSAGE");
    const matchId = typeof message.matchId === "string" ? message.matchId : "";
    if (!matchId) return reject("INVALID_MATCH_ID", "stats_snapshot.matchId 必须是非空字符串", message);
    if (state.matchId !== null && matchId !== state.matchId) {
      return reject("MATCH_MISMATCH", `当前场次 ${state.matchId}，收到 ${matchId}`, message);
    }
    const revision = Number(message.revision);
    if (!Number.isInteger(revision) || revision < 0) {
      return reject("INVALID_REVISION", `revision=${String(message.revision)}`, message);
    }
    if (state.matchId === matchId && revision < state.revision) {
      return reject("STALE_REVISION", `当前 rev ${state.revision}，收到 rev ${revision}`, message);
    }
    const rows = message.statistics && Array.isArray(message.statistics.rows) ? message.statistics.rows : null;
    if (!rows) return reject("INVALID_ROWS", "statistics.rows 不是数组", message);
    if (rows.some((row) => !row || typeof row !== "object" || typeof row.entityId !== "string")) {
      return reject("INVALID_ROWS", "statistics.rows 中存在没有 entityId 的行", message);
    }
    const entities = new Map();
    for (const entity of Array.isArray(message.entities) ? message.entities : []) {
      if (entity && typeof entity === "object" && typeof entity.entityId === "string") {
        entities.set(entity.entityId, clone(entity));
      }
    }
    // Statistics are player-side only. The host already omits enemy rows;
    // keep the same guard here for direct/test snapshots and legacy fixtures.
    const visibleRows = rows.filter((row) => {
      const meta = entities.get(row.entityId);
      return !meta || meta.team !== "enemy";
    });
    const sameRevision = state.matchId === matchId && revision === state.revision;
    const newMatch = state.matchId === null || state.matchId !== matchId;
    if (newMatch) {
      state.matchId = matchId;
      state.expanded.clear();
      state.sameRevisionReplacements = 0;
    } else if (sameRevision) {
      state.sameRevisionReplacements += 1;
    }
    state.revision = revision;
    state.rows = visibleRows.map((row) => clone(row));
    state.entities = entities;
    const liveIds = new Set(state.rows.map((row) => row.entityId));
    for (const id of Array.from(state.expanded)) {
      if (!liveIds.has(id)) state.expanded.delete(id);
    }
    state.snapshotCount += 1;
    state.lastMessageAt = Date.now();
    state.lastStatus = "accepted";
    const normalizedSnapshot = clone(message);
    if (normalizedSnapshot.statistics && Array.isArray(normalizedSnapshot.statistics.rows)) {
      normalizedSnapshot.statistics.rows = visibleRows.map((row) => clone(row));
    }
    state.lastSnapshot = normalizedSnapshot;
    renderTable();
    renderStatusPills();
    updateFooter();
    return { accepted: true, sameRevision };
  }

  function handleHostMessage(raw) {
    let message = raw;
    if (typeof message === "string") {
      try { message = JSON.parse(message); } catch (error) { return reject("BAD_JSON", String(error)); }
    }
    return acceptSnapshot(message);
  }

  function toggleDamage(entityId) {
    if (typeof entityId !== "string" || !entityId) return false;
    if (!state.rows.some((row) => row.entityId === entityId)) return false;
    if (state.expanded.has(entityId)) state.expanded.delete(entityId);
    else state.expanded.add(entityId);
    renderTable();
    return state.expanded.has(entityId);
  }

  function bindEvents() {
    dom.statsBody?.addEventListener("click", (event) => {
      const button = event.target.closest("[data-toggle-damage]");
      if (!button) return;
      toggleDamage(button.dataset.toggleDamage);
    });
  }

  function cacheDom() {
    for (const id of [
      "stats-app", "connection-pill", "match-pill", "revision-pill", "empty-state", "table-wrap",
      "row-count", "stats-body", "snapshot-info", "reject-info",
    ]) {
      const camel = id.replace(/-([a-z])/g, (_, letter) => letter.toUpperCase());
      dom[camel] = $(id);
    }
  }

  function ready() {
    cacheDom();
    bindEvents();
    renderStatusPills();
    updateFooter();
    const bridge = window.chrome?.webview;
    if (!bridge?.postMessage) {
      if (dom.connectionPill) dom.connectionPill.textContent = "未检测到宿主";
      return;
    }
    bridge.addEventListener("message", (event) => {
      const result = handleHostMessage(event.data);
      if (result && result.accepted === false) console.warn("[stats] rejected snapshot", result.reason, state.lastRejected);
    });
    bridge.postMessage({ protocol: 1, type: "stats_ready" });
  }

  window.__re1999StatsTest = {
    getState: () => ({
      matchId: state.matchId,
      revision: state.revision,
      rows: clone(state.rows),
      entities: Array.from(state.entities.values()).map(clone),
      expanded: Array.from(state.expanded),
      snapshotCount: state.snapshotCount,
      sameRevisionReplacements: state.sameRevisionReplacements,
      renderCount: state.renderCount,
      lastRejected: clone(state.lastRejected),
      lastStatus: state.lastStatus,
      lastSnapshot: clone(state.lastSnapshot),
    }),
    toggleDamage: (entityId) => toggleDamage(entityId),
    // Test hook: goes through the same validation/replacement path as host
    // messages. It never accumulates and cannot bypass match/revision checks.
    ingest: (message) => acceptSnapshot(typeof message === "string" ? JSON.parse(message) : message),
    categoryLabel,
  };

  document.addEventListener("DOMContentLoaded", ready);
})();
