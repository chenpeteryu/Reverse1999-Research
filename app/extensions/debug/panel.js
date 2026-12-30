window.BattleExtensions.register("debug", ({state,dom,send,localLog,refreshLocalChrome,reportState,selectedStage,esc,openModal}) => {
  function noticesHtml() {
    return (state.catalog?.notices || []).map((notice) => `<li>${esc(notice)}</li>`).join("");
  }

  function evidenceModalHtml(mode) {
    const stage = selectedStage();
    const characters = state.catalog?.characters || [];
    const stageRows = stage ? [
      ["id / episode", `${stage.id} / ${stage.episodeId}`],
      ["chapter", `${stage.chapterId} · ${stage.chapterName} / ${stage.chapterNameEn}`],
      ["battle / group / scene", `${stage.battleId} / ${stage.monsterGroupId} / ${stage.sceneId} → ${stage.sceneLevelId}`],
      ["scene resource", stage.sceneResName],
      ["limits", `maxRound=${stage.maxRound} · playerMax=${stage.playerMax} · monsterMax=${stage.monsterMax} · roleNum=${stage.roleNum}`],
      ["enemy slots", (stage.enemySlots || []).map((slot) => `#${slot.slot}:${slot.characterId}`).join(" ")],
      ["background / cover", `${stage.backgroundAssetId} / ${stage.coverAssetId}`],
      ["BGM / ambient / chapter music", `${stage.bgm?.rawId} (${stage.bgm?.status}) · ${stage.ambientSound?.rawId} (${stage.ambientSound?.status}) · ${stage.chapterMusicRawId}`],
    ] : [];
    const skillRows = characters.map((character) => {
      const names = (character.skills || []).map((skill) => `${skill.id} ${skill.name}`).slice(0, 10).join("、");
      return `<tr><td><code>${esc(character.id)}</code></td><td>${esc(character.name)}</td><td>${esc(names)}</td></tr>`;
    }).join("");
    const stageRowsHtml = stageRows.map(([label, value]) => `<tr><td>${esc(label)}</td><td><code>${esc(value)}</code></td></tr>`).join("");
    return `
      <h3>关卡接口：${esc(stage?.name || "")}</h3>
      <table class="evidence-table"><tbody>${stageRowsHtml}</tbody></table>
      <p class="muted">舞台规则原文字段：<code>winCondition</code>、<code>advancedCondition</code>、<code>hiddenRule</code>、<code>additionRule</code>、<code>myStance</code>、<code>actionRule</code> 均保留于 <code>app/resources/interfaces/stages/stage_10805/definition.json</code>。空字段未补造；候选同号关系未改写为规则。</p>
      <h3>角色接口（含敌我）</h3>
      <table class="evidence-table"><thead><tr><th>id</th><th>name</th><th>技能（静态配置）</th></tr></thead><tbody>${skillRows}</tbody></table>
      <h3>当前已导入资源</h3>
      <pre>${esc(Object.keys(state.assets).join("\n"))}</pre>
      <h3>数据接口提醒</h3>
      <ul>${noticesHtml()}</ul>
    `;
  }

  function openEvidenceModal(mode) {
    openModal(mode === "stage" ? "关卡数据与接口依据" : "接口、资源与证据", evidenceModalHtml(mode));
  }

  return {buttons:[dom.stageInfo,dom.battleData,dom.battleIntel],show:openEvidenceModal};
});
