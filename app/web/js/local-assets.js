/* Reverse1999Local — local battle asset/animation adapter (extension C).
 *
 * This module only maps entityId / characterId / skillId to the interface
 * assets already loaded by the host. It never bundles or copies original art.
 * Missing assets degrade to an explicit placeholder and still complete exactly
 * once; sessions can be cancelled/disposed when leaving a local match.
 */
(() => {
  "use strict";

  const LOG_PREFIX = "[LocalAssets]";
  const defaultLog = (message, details) => {
    if (details === undefined) console.info(LOG_PREFIX, message);
    else console.info(LOG_PREFIX, message, details);
  };

  const moduleState = {
    mapping: null,
    mappingUrl: null,
    mappingPromise: null,
    catalog: null,
    assets: {},
    log: defaultLog,
    nextTokenId: 1,
  };

  function normalizeSpeed(value) {
    const number = Number(value);
    if (!Number.isFinite(number) || number <= 0) return 1;
    return Math.max(0.1, Math.min(8, number));
  }

  function characterFromCatalog(characterId) {
    if (!characterId) return null;
    const characters = moduleState.catalog?.characters || [];
    return characters.find((item) => String(item.id) === String(characterId)) || null;
  }

  function mappingCharacter(characterId) {
    if (!characterId || !moduleState.mapping) return null;
    return moduleState.mapping.characters?.[characterId] || null;
  }

  function mappingEntity(entityId) {
    if (!entityId || !moduleState.mapping) return null;
    return moduleState.mapping.fixtureEntities?.[entityId] || null;
  }

  function mappingSkill(skillId) {
    if (skillId === null || skillId === undefined || !moduleState.mapping) return null;
    const key = String(skillId);
    const fixture = moduleState.mapping.fixtureSkills?.[key];
    return fixture || null;
  }

  function firstGlyph(text, fallback = "?") {
    const value = String(text || "").trim();
    if (!value) return fallback;
    return Array.from(value)[0] || fallback;
  }

  function resolveActor(entity = {}, options = {}) {
    const entityId = String(entity.entityId ?? "");
    const characterId = String(entity.characterId ?? options.characterId ?? "");
    const character = characterFromCatalog(characterId);
    const mapCharacter = mappingCharacter(characterId);
    const fixture = mappingEntity(entityId);
    const label = options.label
      || entity.label
      || character?.name
      || mapCharacter?.name
      || fixture?.label
      || characterId
      || entityId
      || "未命名单位";
    const battleAssetId = character?.battleAssetId || mapCharacter?.battleAssetId || "";
    const asset = battleAssetId ? moduleState.assets?.[battleAssetId] : null;
    const hasSpine = Boolean(asset && asset.type === "spine");
    const placeholder = !hasSpine;
    let reason = "";
    if (placeholder) {
      if (fixture?.synthetic) reason = "合成夹具实体，无正式角色素材";
      else if (!characterId) reason = "实体没有 characterId";
      else if (!character && !mapCharacter) reason = "角色目录中不存在该 characterId";
      else if (!battleAssetId) reason = "角色未声明 battleAssetId";
      else reason = "battleAssetId 不在已加载资源目录中";
    }
    const animations = character?.animations && typeof character.animations === "object"
      ? character.animations
      : (mapCharacter?.animations && typeof mapCharacter.animations === "object" ? mapCharacter.animations : {});
    const available = new Set(Array.isArray(mapCharacter?.availableAnimations) ? mapCharacter.availableAnimations : []);
    for (const value of Object.values(animations)) {
      if (typeof value === "string" && value) available.add(value);
    }
    return {
      entityId,
      characterId,
      label,
      team: entity.team || fixture?.team || character?.team || mapCharacter?.team || "",
      battleAssetId,
      portraitAssetId: character?.portraitAssetId || mapCharacter?.portraitAssetId || "",
      animations,
      availableAnimations: Array.from(available),
      hasSpine,
      placeholder,
      placeholderGlyph: firstGlyph(fixture?.placeholderGlyph || label, firstGlyph(entityId, "?")),
      synthetic: Boolean(fixture?.synthetic),
      reason,
      asset,
    };
  }

  function resolveSkill(skillId, characterId) {
    const idText = String(skillId ?? "");
    const character = characterFromCatalog(characterId);
    const catalogSkill = Array.isArray(character?.skills)
      ? character.skills.find((item) => String(item.id) === idText)
      : null;
    const mapCharacter = mappingCharacter(characterId);
    const mapped = mapCharacter?.skills?.[idText] || null;
    const fixture = mappingSkill(skillId);
    const found = catalogSkill || mapped || fixture || null;
    const name = catalogSkill?.name || mapped?.name || fixture?.name || `技能 #${idText || "?"}`;
    const presentationAnimation = catalogSkill?.presentationAnimation
      || mapped?.presentationAnimation
      || fixture?.presentationAnimation
      || "";
    return {
      skillId: skillId,
      characterId: characterId || "",
      name,
      group: catalogSkill?.group || mapped?.group || fixture?.group || "",
      rank: Number(catalogSkill?.rank ?? mapped?.rank ?? fixture?.rank ?? 0) || 0,
      description: catalogSkill?.description || "",
      presentationAnimation,
      source: catalogSkill ? "catalog" : (mapped ? "mapping" : (fixture ? "fixture" : "missing")),
      synthetic: Boolean(fixture?.synthetic),
      placeholder: !catalogSkill && !mapped && !fixture,
    };
  }

  function inferDurationMs(skill, hint) {
    const value = Number(hint);
    if (Number.isFinite(value) && value > 0) return value;
    return 620;
  }

  function createSession(options = {}) {
    const sessionLog = typeof options.onLog === "function" ? options.onLog : moduleState.log;
    let speed = normalizeSpeed(options.speed);
    let disposed = false;
    const tokens = new Set();
    const stats = { scheduled: 0, completed: 0, placeholder: 0, cancelled: 0, errors: 0 };

    function safeCall(callback, payload, kind) {
      if (typeof callback !== "function") return;
      try {
        callback(payload);
      } catch (error) {
        stats.errors += 1;
        sessionLog(`${kind} callback threw`, { error: String(error), payload });
      }
    }

    function settle(token, outcome) {
      if (!token || token.done) return;
      token.done = true;
      tokens.delete(token);
      if (token.timer !== null) {
        window.clearTimeout(token.timer);
        token.timer = null;
      }
      if (outcome.ok) {
        stats.completed += 1;
        safeCall(token.callbacks.onComplete, outcome, "onComplete");
      } else if (outcome.cancelled) {
        stats.cancelled += 1;
        safeCall(token.callbacks.onCancel, outcome, "onCancel");
      } else {
        stats.errors += 1;
        safeCall(token.callbacks.onError, outcome, "onError");
      }
      token.callbacks = {};
      token.resolve(outcome);
    }

    function playAction(action = {}) {
      return new Promise((resolve) => {
        const callbacks = {
          onComplete: action.onComplete,
          onError: action.onError,
          onCancel: action.onCancel,
        };
        if (disposed) {
          const outcome = {
            ok: false,
            cancelled: true,
            disposed: true,
            placeholder: true,
            reason: "session-disposed",
            actor: null,
            skill: null,
          };
          safeCall(callbacks.onCancel, outcome, "onCancel");
          resolve(outcome);
          return;
        }

        let actor;
        let skill;
        try {
          actor = resolveActor(action.actorEntity || {}, { label: action.actorLabel });
          skill = resolveSkill(action.skillId, action.characterId || actor.characterId);
        } catch (error) {
          const outcome = {
            ok: false,
            cancelled: false,
            placeholder: true,
            error: String(error),
            reason: "resolution-error",
            actor: null,
            skill: null,
          };
          safeCall(callbacks.onError, outcome, "onError");
          stats.errors += 1;
          resolve(outcome);
          return;
        }

        const token = {
          id: moduleState.nextTokenId++,
          done: false,
          timer: null,
          callbacks,
          resolve,
          actor,
          skill,
          placeholder: true,
          played: false,
          durationMs: 0,
        };

        let played = false;
        let playError = "";
        if (!actor.placeholder && skill.presentationAnimation && typeof action.playAnimation === "function") {
          try {
            played = Boolean(action.playAnimation(actor, skill));
          } catch (error) {
            playError = String(error);
          }
        }
        const placeholder = !played;
        let placeholderReason = "";
        if (placeholder) {
          if (playError) placeholderReason = `动画播放失败：${playError}`;
          else if (actor.placeholder) placeholderReason = actor.reason || "角色素材缺失";
          else if (skill.placeholder) placeholderReason = "技能映射缺失";
          else placeholderReason = "播放器未接受该动画，使用降级演出";
        }
        const info = {
          actor,
          skill,
          placeholder,
          reason: placeholderReason,
          message: `${actor.label} · ${skill.name}${placeholder ? "（占位/降级）" : ` → ${skill.presentationAnimation}`}`,
        };
        if (placeholder) {
          stats.placeholder += 1;
          safeCall(action.onPlaceholder, info, "onPlaceholder");
          sessionLog("placeholder animation", info);
        }
        const baseDuration = played
          ? inferDurationMs(skill, action.durationHintMs)
          : Math.min(420, Math.max(180, Number(action.placeholderMs) || 320));
        const durationMs = Math.max(0, Math.round(baseDuration / speed));
        token.placeholder = placeholder;
        token.played = played;
        token.durationMs = durationMs;
        stats.scheduled += 1;

        token.timer = window.setTimeout(() => {
          settle(token, {
            ok: true,
            cancelled: false,
            placeholder,
            played,
            reason: info.reason,
            actor,
            skill,
            durationMs,
            info,
          });
        }, durationMs);
        tokens.add(token);
        sessionLog("action scheduled", {
          tokenId: token.id,
          actor: actor.label,
          skill: skill.name,
          played,
          placeholder,
          durationMs,
          speed,
        });
      });
    }

    function cancel(token, reason = "cancelled") {
      if (!token || token.done) return;
      settle(token, {
        ok: false,
        cancelled: true,
        placeholder: token.placeholder,
        reason,
        actor: token.actor || null,
        skill: token.skill || null,
      });
    }

    function cancelAll(reason = "cancelled") {
      for (const token of Array.from(tokens)) {
        cancel(token, reason);
      }
    }

    const session = {
      playAction,
      loadActor: async (entity, options = {}) => {
        const descriptor = resolveActor(entity, options);
        if (descriptor.placeholder) {
          stats.placeholder += 1;
          sessionLog("actor placeholder", {
            entityId: descriptor.entityId,
            characterId: descriptor.characterId,
            reason: descriptor.reason,
          });
        }
        return descriptor;
      },
      cancel,
      cancelAll,
      setSpeed(value) {
        speed = normalizeSpeed(value);
        return speed;
      },
      getSpeed() {
        return speed;
      },
      isDisposed() {
        return disposed;
      },
      getStats() {
        return { ...stats, active: tokens.size, disposed };
      },
      dispose(reason = "disposed") {
        if (disposed) return;
        cancelAll(reason);
        disposed = true;
        tokens.clear();
        sessionLog("session disposed", { reason });
      },
    };
    return session;
  }

  async function init(options = {}) {
    if (typeof options.onLog === "function") moduleState.log = options.onLog;
    const mappingUrl = options.mappingUrl || "./local-assets-map.json";
    moduleState.mappingUrl = mappingUrl;
    if (moduleState.mapping) return moduleState.mapping;
    if (moduleState.mappingPromise) return moduleState.mappingPromise;
    moduleState.mappingPromise = (async () => {
      try {
        const response = await fetch(mappingUrl, { cache: "no-store" });
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        const mapping = await response.json();
        if (!mapping || typeof mapping !== "object") throw new Error("映射表不是对象");
        moduleState.mapping = mapping;
        moduleState.log("mapping loaded", {
          characters: Object.keys(mapping.characters || {}).length,
          stages: Object.keys(mapping.stages || {}).length,
          fixtureEntities: Object.keys(mapping.fixtureEntities || {}).length,
        });
        return mapping;
      } catch (error) {
        moduleState.log("mapping unavailable; catalog/fixture fallback only", { error: String(error) });
        moduleState.mapping = {};
        return moduleState.mapping;
      }
    })();
    return moduleState.mappingPromise;
  }

  function configure(options = {}) {
    if (options.catalog) moduleState.catalog = options.catalog;
    if (options.assets) moduleState.assets = options.assets;
    if (typeof options.onLog === "function") moduleState.log = options.onLog;
  }

  window.LocalAssets = {
    init,
    configure,
    resolveActor,
    resolveSkill,
    createSession,
    getMapping: () => moduleState.mapping,
    getLog: () => moduleState.log,
  };
})();
