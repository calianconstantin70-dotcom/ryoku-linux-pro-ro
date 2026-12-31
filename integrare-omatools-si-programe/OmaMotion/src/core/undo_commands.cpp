#include "undo_commands.hpp"
#include "i18n.hpp"

#include <algorithm>
#include <cmath>

namespace omamotion {

namespace {

void notifyStructure(const UndoContext &ctx) {
    if (ctx.onStructureChanged) ctx.onStructureChanged();
}

void notifyVisual(const UndoContext &ctx) {
    if (ctx.onVisualChanged) ctx.onVisualChanged();
}

} // namespace

// ── AddLayerCommand ──────────────────────────────────────────────────────────
AddLayerCommand::AddLayerCommand(UndoContext ctx, Layer layer, int insertIndex, const QString &text)
    : QUndoCommand(text.isEmpty() ? tr("Adaugă strat: %1", "Add layer: %1").arg(layer.name) : text),
      m_ctx(std::move(ctx)), m_layer(std::move(layer)), m_index(insertIndex) {
    if (m_ctx.selectedLayerId) m_prevSelectedId = *m_ctx.selectedLayerId;
}

void AddLayerCommand::redo() {
    if (!m_ctx.project) return;
    const int idx = std::clamp(m_index, 0, static_cast<int>(m_ctx.project->layers.size()));
    m_ctx.project->layers.insert(idx, m_layer);
    if (m_ctx.selectedLayerId) *m_ctx.selectedLayerId = m_layer.id;
    notifyStructure(m_ctx);
}

void AddLayerCommand::undo() {
    if (!m_ctx.project) return;
    const int idx = m_ctx.project->indexOfLayer(m_layer.id);
    if (idx >= 0) m_ctx.project->layers.removeAt(idx);
    if (m_ctx.selectedLayerId) *m_ctx.selectedLayerId = m_prevSelectedId;
    notifyStructure(m_ctx);
}

// ── RemoveLayerCommand ───────────────────────────────────────────────────────
RemoveLayerCommand::RemoveLayerCommand(UndoContext ctx, const QString &layerId, const QString &text)
    : QUndoCommand(text.isEmpty() ? tr("Șterge strat", "Remove layer") : text),
      m_ctx(std::move(ctx)), m_layerId(layerId) {
    if (m_ctx.project) {
        m_index = m_ctx.project->indexOfLayer(layerId);
        if (m_index >= 0) {
            m_removed = m_ctx.project->layers[m_index];
            m_valid = true;
            setText(tr("Șterge strat: %1", "Remove layer: %1").arg(m_removed.name));
        }
    }
}

void RemoveLayerCommand::redo() {
    if (!m_valid || !m_ctx.project) return;
    const int idx = m_ctx.project->indexOfLayer(m_layerId);
    if (idx >= 0) m_ctx.project->layers.removeAt(idx);
    if (m_ctx.selectedLayerId && *m_ctx.selectedLayerId == m_layerId) {
        *m_ctx.selectedLayerId = m_ctx.project->layers.isEmpty() ? QString() : m_ctx.project->layers.first().id;
    }
    notifyStructure(m_ctx);
}

void RemoveLayerCommand::undo() {
    if (!m_valid || !m_ctx.project) return;
    const int idx = std::clamp(m_index, 0, static_cast<int>(m_ctx.project->layers.size()));
    m_ctx.project->layers.insert(idx, m_removed);
    if (m_ctx.selectedLayerId) *m_ctx.selectedLayerId = m_removed.id;
    notifyStructure(m_ctx);
}

// ── DuplicateLayerCommand ────────────────────────────────────────────────────
DuplicateLayerCommand::DuplicateLayerCommand(UndoContext ctx, const QString &sourceLayerId,
                                             const QString &newId, const QString &text)
    : QUndoCommand(text.isEmpty() ? tr("Duplică strat", "Duplicate layer") : text),
      m_ctx(std::move(ctx)) {
    if (m_ctx.selectedLayerId) m_prevSelectedId = *m_ctx.selectedLayerId;
    if (m_ctx.project) {
        const int idx = m_ctx.project->indexOfLayer(sourceLayerId);
        if (idx >= 0) {
            m_copy = m_ctx.project->layers[idx];
            m_copy.id = newId;
            m_copy.name += tr(" (copie)", " (copy)");
            m_insertIndex = idx;
            m_valid = true;
            setText(tr("Duplică strat: %1", "Duplicate layer: %1").arg(m_ctx.project->layers[idx].name));
        }
    }
}

void DuplicateLayerCommand::redo() {
    if (!m_valid || !m_ctx.project) return;
    const int idx = std::clamp(m_insertIndex, 0, static_cast<int>(m_ctx.project->layers.size()));
    m_ctx.project->layers.insert(idx, m_copy);
    if (m_ctx.selectedLayerId) *m_ctx.selectedLayerId = m_copy.id;
    notifyStructure(m_ctx);
}

void DuplicateLayerCommand::undo() {
    if (!m_valid || !m_ctx.project) return;
    const int idx = m_ctx.project->indexOfLayer(m_copy.id);
    if (idx >= 0) m_ctx.project->layers.removeAt(idx);
    if (m_ctx.selectedLayerId) *m_ctx.selectedLayerId = m_prevSelectedId;
    notifyStructure(m_ctx);
}

// ── ReorderLayerCommand ──────────────────────────────────────────────────────
ReorderLayerCommand::ReorderLayerCommand(UndoContext ctx, int fromIndex, int toIndex, const QString &text)
    : QUndoCommand(text.isEmpty() ? tr("Reordonează strat", "Reorder layer") : text),
      m_ctx(std::move(ctx)), m_from(fromIndex), m_to(toIndex) {}

void ReorderLayerCommand::applyMove(int src, int dst) {
    if (!m_ctx.project) return;
    const int n = m_ctx.project->layers.size();
    if (src < 0 || src >= n || dst < 0 || dst >= n || src == dst) return;
    Layer moved = m_ctx.project->layers.takeAt(src);
    m_ctx.project->layers.insert(dst, std::move(moved));
    notifyStructure(m_ctx);
}

void ReorderLayerCommand::redo() { applyMove(m_from, m_to); }
void ReorderLayerCommand::undo() { applyMove(m_to, m_from); }

// ── RenameLayerCommand ───────────────────────────────────────────────────────
RenameLayerCommand::RenameLayerCommand(UndoContext ctx, const QString &layerId,
                                       const QString &oldName, const QString &newName)
    : QUndoCommand(tr("Redenumește strat", "Rename layer")),
      m_ctx(std::move(ctx)), m_layerId(layerId), m_oldName(oldName), m_newName(newName) {}

void RenameLayerCommand::redo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        l->name = m_newName;
        notifyStructure(m_ctx);
    }
}

void RenameLayerCommand::undo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        l->name = m_oldName;
        notifyStructure(m_ctx);
    }
}

// ── ToggleLayerFlagCommand ───────────────────────────────────────────────────
ToggleLayerFlagCommand::ToggleLayerFlagCommand(UndoContext ctx, const QString &layerId,
                                               LayerFlag flag, bool oldVal, bool newVal)
    : QUndoCommand(flag == LayerFlag::Visible
                       ? tr("Comută vizibilitate strat", "Toggle layer visibility")
                       : (flag == LayerFlag::Locked
                              ? tr("Comută blocare strat", "Toggle layer lock")
                              : tr("Comută mod Solo strat", "Toggle layer solo"))),
      m_ctx(std::move(ctx)), m_layerId(layerId), m_flag(flag), m_oldVal(oldVal), m_newVal(newVal) {}

void ToggleLayerFlagCommand::applyVal(bool v) {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        switch (m_flag) {
        case LayerFlag::Visible: l->visible = v; break;
        case LayerFlag::Locked:  l->locked = v; break;
        case LayerFlag::Solo:    l->solo = v; break;
        }
        notifyStructure(m_ctx);
    }
}

void ToggleLayerFlagCommand::redo() { applyVal(m_newVal); }
void ToggleLayerFlagCommand::undo() { applyVal(m_oldVal); }

// ── ChangeBlendModeCommand ───────────────────────────────────────────────────
ChangeBlendModeCommand::ChangeBlendModeCommand(UndoContext ctx, const QString &layerId,
                                               BlendMode oldMode, BlendMode newMode)
    : QUndoCommand(tr("Schimbă mod amestecare", "Change blend mode")),
      m_ctx(std::move(ctx)), m_layerId(layerId), m_oldMode(oldMode), m_newMode(newMode) {}

void ChangeBlendModeCommand::redo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        l->blendMode = m_newMode;
        notifyVisual(m_ctx);
    }
}

void ChangeBlendModeCommand::undo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        l->blendMode = m_oldMode;
        notifyVisual(m_ctx);
    }
}

// ── LayerTrackCommand ────────────────────────────────────────────────────────
LayerTrackCommand::LayerTrackCommand(UndoContext ctx, const QString &layerId, PropId prop,
                                     const PropertyTrack &before, const PropertyTrack &after,
                                     const QString &text, int mergeId)
    : QUndoCommand(text.isEmpty() ? propLabel(prop) : text),
      m_ctx(std::move(ctx)), m_layerId(layerId), m_prop(prop),
      m_before(before), m_after(after), m_mergeId(mergeId) {}

void LayerTrackCommand::redo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        l->track(m_prop) = m_after;
        notifyVisual(m_ctx);
    }
}

void LayerTrackCommand::undo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        l->track(m_prop) = m_before;
        notifyVisual(m_ctx);
    }
}

bool LayerTrackCommand::mergeWith(const QUndoCommand *other) {
    if (m_mergeId < 0 || other->id() != m_mergeId) return false;
    const auto *o = static_cast<const LayerTrackCommand *>(other);
    if (o->m_layerId != m_layerId || o->m_prop != m_prop) return false;
    m_after = o->m_after;
    return true;
}

// ── SetLayerTimingCommand ────────────────────────────────────────────────────
SetLayerTimingCommand::SetLayerTimingCommand(UndoContext ctx, const QString &layerId,
                                             double oldStart, double oldDur,
                                             double newStart, double newDur,
                                             const QString &text)
    : QUndoCommand(text.isEmpty() ? tr("Mută / taie clip", "Move / trim clip") : text),
      m_ctx(std::move(ctx)), m_layerId(layerId),
      m_oldStart(oldStart), m_oldDur(oldDur),
      m_newStart(newStart), m_newDur(newDur) {}

void SetLayerTimingCommand::redo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        l->startTime = m_newStart;
        l->duration = m_newDur;
        notifyVisual(m_ctx);
    }
}

void SetLayerTimingCommand::undo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        l->startTime = m_oldStart;
        l->duration = m_oldDur;
        notifyVisual(m_ctx);
    }
}

// ── ModifyEffectCommand ──────────────────────────────────────────────────────
ModifyEffectCommand::ModifyEffectCommand(UndoContext ctx, const QString &layerId,
                                         const LayerEffects &before, const LayerEffects &after,
                                         const QString &text)
    : QUndoCommand(text.isEmpty() ? tr("Ajustează efecte", "Adjust effects") : text),
      m_ctx(std::move(ctx)), m_layerId(layerId), m_before(before), m_after(after) {}

void ModifyEffectCommand::redo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        l->applyEffectsSnapshot(m_after);
        notifyVisual(m_ctx);
    }
}

void ModifyEffectCommand::undo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        l->applyEffectsSnapshot(m_before);
        notifyVisual(m_ctx);
    }
}

// ── LayerSnapshotCommand ─────────────────────────────────────────────────────
LayerSnapshotCommand::LayerSnapshotCommand(UndoContext ctx, const QString &layerId,
                                           const Layer &before, const Layer &after,
                                           const QString &text, int mergeId)
    : QUndoCommand(text.isEmpty() ? tr("Modifică proprietăți strat", "Edit layer properties") : text),
      m_ctx(std::move(ctx)), m_layerId(layerId), m_before(before), m_after(after), m_mergeId(mergeId) {}

void LayerSnapshotCommand::redo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        *l = m_after;
        notifyVisual(m_ctx);
    }
}

void LayerSnapshotCommand::undo() {
    if (!m_ctx.project) return;
    if (Layer *l = m_ctx.project->findLayer(m_layerId)) {
        *l = m_before;
        notifyVisual(m_ctx);
    }
}

bool LayerSnapshotCommand::mergeWith(const QUndoCommand *other) {
    if (m_mergeId < 0 || other->id() != m_mergeId) return false;
    const auto *o = static_cast<const LayerSnapshotCommand *>(other);
    if (o->m_layerId != m_layerId) return false;
    m_after = o->m_after;
    return true;
}

// ── CompSettingsCommand ──────────────────────────────────────────────────────
CompSettingsCommand::CompSettingsCommand(UndoContext ctx, const CompSettings &before, const CompSettings &after)
    : QUndoCommand(tr("Setări compoziție", "Composition settings")),
      m_ctx(std::move(ctx)), m_before(before), m_after(after) {}

void CompSettingsCommand::redo() {
    if (!m_ctx.project) return;
    m_ctx.project->applyCompSettings(m_after);
    notifyStructure(m_ctx);
}

void CompSettingsCommand::undo() {
    if (!m_ctx.project) return;
    m_ctx.project->applyCompSettings(m_before);
    notifyStructure(m_ctx);
}

// ── ReplaceProjectCommand ────────────────────────────────────────────────────
ReplaceProjectCommand::ReplaceProjectCommand(UndoContext ctx, const MotionProject &before,
                                             const MotionProject &after, const QString &text)
    : QUndoCommand(text.isEmpty() ? tr("Încarcă proiect", "Load project") : text),
      m_ctx(std::move(ctx)), m_before(before), m_after(after) {
    if (m_ctx.selectedLayerId) m_prevSel = *m_ctx.selectedLayerId;
    m_nextSel = m_after.layers.isEmpty() ? QString() : m_after.layers.first().id;
}

void ReplaceProjectCommand::redo() {
    if (!m_ctx.project) return;
    *m_ctx.project = m_after;
    if (m_ctx.selectedLayerId) *m_ctx.selectedLayerId = m_nextSel;
    notifyStructure(m_ctx);
}

void ReplaceProjectCommand::undo() {
    if (!m_ctx.project) return;
    *m_ctx.project = m_before;
    if (m_ctx.selectedLayerId) *m_ctx.selectedLayerId = m_prevSel;
    notifyStructure(m_ctx);
}

// ── Keyframe Helpers ─────────────────────────────────────────────────────────
QUndoCommand *makeToggleKeyframeCommand(UndoContext ctx, const QString &layerId,
                                        PropId prop, double time, EasingType easing) {
    if (!ctx.project) return nullptr;
    Layer *l = ctx.project->findLayer(layerId);
    if (!l) return nullptr;
    const PropertyTrack before = l->track(prop);
    PropertyTrack after = before;
    QString label;
    if (!after.removeKeyframeAt(time, 0.04)) {
        after.setKeyframe(time, l->eval(prop, time), easing);
        label = tr("Adaugă keyframe: %1", "Add keyframe: %1").arg(propLabel(prop));
    } else {
        label = tr("Șterge keyframe: %1", "Remove keyframe: %1").arg(propLabel(prop));
    }
    return new LayerTrackCommand(std::move(ctx), layerId, prop, before, after, label);
}

QUndoCommand *makeMoveKeyframeCommand(UndoContext ctx, const QString &layerId,
                                      PropId prop, int keyIndex, double newTime, double newValue) {
    if (!ctx.project) return nullptr;
    Layer *l = ctx.project->findLayer(layerId);
    if (!l) return nullptr;
    const PropertyTrack before = l->track(prop);
    if (keyIndex < 0 || keyIndex >= before.keys.size()) return nullptr;
    PropertyTrack after = before;
    after.keys[keyIndex].time = std::max(0.0, newTime);
    after.keys[keyIndex].value = newValue;
    after.sortKeys();
    return new LayerTrackCommand(std::move(ctx), layerId, prop, before, after,
                                 tr("Mută keyframe: %1", "Move keyframe: %1").arg(propLabel(prop)));
}

QUndoCommand *makeChangeEasingCommand(UndoContext ctx, const QString &layerId, double nearTime,
                                      EasingType easing, double c1x, double c1y, double c2x, double c2y) {
    if (!ctx.project) return nullptr;
    Layer *l = ctx.project->findLayer(layerId);
    if (!l) return nullptr;
    const Layer before = *l;
    Layer after = before;
    bool touched = false;
    const PropId props[] = {
        PropId::PosX, PropId::PosY, PropId::ScaleX, PropId::ScaleY,
        PropId::Rotation, PropId::Opacity, PropId::Blur, PropId::Glow,
        PropId::Contrast, PropId::Saturation, PropId::Brightness
    };
    for (PropId pid : props) {
        for (auto &k : after.track(pid).keys) {
            if (std::abs(k.time - nearTime) <= 0.15) {
                k.easing = easing;
                k.c1x = c1x;
                k.c1y = c1y;
                k.c2x = c2x;
                k.c2y = c2y;
                touched = true;
            }
        }
    }
    if (!touched) return nullptr;
    return new LayerSnapshotCommand(std::move(ctx), layerId, before, after,
                                    tr("Schimbă curba easing", "Change easing curve"));
}

} // namespace omamotion
