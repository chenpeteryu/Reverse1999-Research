window.BattleExtensions.register("statistics", ({state,dom,localEntityLabel,send,localLog,refreshLocalChrome,reportState,selectedStage,esc,openModal}) => {
  function toggleLocalStatsWindow() {
    const local = state.local;
    if (!local.active || !local.matchId) return;
    const opening = !local.statsOpen;
    const type = opening ? "stats_open" : "stats_close";
    if (!send({ protocol: 1, type, matchId: local.matchId })) return;
    local.statsOpen = opening;
    localLog(opening ? `请求打开独立统计窗口（matchId=${local.matchId}）。` : `请求关闭独立统计窗口（matchId=${local.matchId}）。`);
    state.lastAction = opening ? "local:stats_open" : "local:stats_close";
    refreshLocalChrome();
    reportState();
  }

  function localStatisticsRows(localState = state.local.state) {
    const rows = Array.isArray(localState?.statistics?.rows) ? localState.statistics.rows : [];
    const teams = new Map((localState?.battle?.entities || []).map((entity) => [entity.entityId, entity.team]));
    return rows.filter((row) => row && row.entityId && teams.get(row.entityId) !== "enemy");
  }

  function finish(battle) {
    const rows=localStatisticsRows();
    const entityMap = new Map((battle.entities || []).map((entity) => [entity.entityId, entity]));
    const rowLabel = (entityId) => {
      const entity = entityMap.get(entityId);
      if (entity) return localEntityLabel(entity);
      if (window.LocalAssets?.resolveActor) {
        try { return window.LocalAssets.resolveActor({ entityId, characterId: "" }).label; } catch (error) { /* ignore */ }
      }
      return entityId;
    };
    const body = rows.map((row) => `<tr data-entity-id="${esc(row.entityId)}">
      <td><strong>${esc(rowLabel(row.entityId))}</strong> <code>${esc(row.entityId)}</code></td>
      <td class="num">${esc(Number(row.damageDealt) || 0)}</td>
      <td class="num">${esc(Number(row.damageTaken) || 0)}</td>
      <td class="num">${esc(Number(row.healingDone) || 0)}</td>
    </tr>`).join("");
    if (dom.resultSettlement) {
      dom.resultSettlement.hidden = false;
      dom.resultSettlement.innerHTML = `<div class="local-final-title">最终统计（仅我方 · 来自 statistics.rows，整表展示）</div>
        <table class="local-final-table">
          <thead><tr><th>实体</th><th class="num">造成伤害</th><th class="num">受到伤害</th><th class="num">提供治疗</th></tr></thead>
          <tbody>${body || '<tr><td colspan="4" class="muted">statistics.rows 为空</td></tr>'}</tbody>
        </table>
        <div class="local-final-hint">分类明细、阵亡与替补记录请打开独立统计窗口查看；本面板不累加 events。</div>`;
    }
    if (dom.resultNote) {
      dom.resultNote.textContent = "本地模式仅展示我方实体的统计（敌方不建行，敌方对己方造成的伤害计入我方受到伤害）；不推断胜败、不计算奖励。测试夹具中的 A/E/S 与技能编号均为合成标识。";
    }
  }
  return {finish,rows:localStatisticsRows,buttons:[dom.battleStats,dom.resultStats],show:toggleLocalStatsWindow};
});
