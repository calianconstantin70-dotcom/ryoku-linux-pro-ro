#pragma once

#include "model.hpp"

#include <QUndoCommand>
#include <functional>

namespace omamotion {

// Callback fired whenever an undo/redo command mutates the project
struct UndoContext {
    MotionProject *project = nullptr;
    QString *selectedLayerId = nullptr;
    std::function<void()> onStructureChanged;
    std::function<void()> onVisualChanged;
};

class AddLayerCommand : public QUndoCommand {
public:
    AddLayerCommand(UndoContext ctx, Layer layer, int insertIndex = 0, const QString &text = {});
    void undo() override;
    void redo() override;

private:
    UndoContext m_ctx;
    Layer m_layer;
    int m_index = 0;
    QString m_prevSelectedId;
};

class RemoveLayerCommand : public QUndoCommand {
public:
    RemoveLayerCommand(UndoContext ctx, const QString &layerId, const QString &text = {});
    void undo() override;
    void redo() override;

private:
    UndoContext m_ctx;
    Layer m_removed;
    int m_index = -1;
    QString m_layerId;
    bool m_valid = false;
};

class DuplicateLayerCommand : public QUndoCommand {
public:
    DuplicateLayerCommand(UndoContext ctx, const QString &sourceLayerId, const QString &newId, const QString &text = {});
    void undo() override;
    void redo() override;

private:
    UndoContext m_ctx;
    Layer m_copy;
    int m_insertIndex = 0;
    QString m_prevSelectedId;
    bool m_valid = false;
};

class ReorderLayerCommand : public QUndoCommand {
public:
    ReorderLayerCommand(UndoContext ctx, int fromIndex, int toIndex, const QString &text = {});
    void undo() override;
    void redo() override;

private:
    void applyMove(int src, int dst);
    UndoContext m_ctx;
    int m_from = -1;
    int m_to = -1;
};

class RenameLayerCommand : public QUndoCommand {
public:
    RenameLayerCommand(UndoContext ctx, const QString &layerId, const QString &oldName, const QString &newName);
    void undo() override;
    void redo() override;

private:
    UndoContext m_ctx;
    QString m_layerId;
    QString m_oldName;
    QString m_newName;
};

class ToggleLayerFlagCommand : public QUndoCommand {
public:
    ToggleLayerFlagCommand(UndoContext ctx, const QString &layerId, LayerFlag flag, bool oldVal, bool newVal);
    void undo() override;
    void redo() override;

private:
    void applyVal(bool v);
    UndoContext m_ctx;
    QString m_layerId;
    LayerFlag m_flag;
    bool m_oldVal;
    bool m_newVal;
};

class ChangeBlendModeCommand : public QUndoCommand {
public:
    ChangeBlendModeCommand(UndoContext ctx, const QString &layerId, BlendMode oldMode, BlendMode newMode);
    void undo() override;
    void redo() override;

private:
    UndoContext m_ctx;
    QString m_layerId;
    BlendMode m_oldMode;
    BlendMode m_newMode;
};

class LayerTrackCommand : public QUndoCommand {
public:
    LayerTrackCommand(UndoContext ctx, const QString &layerId, PropId prop,
                      const PropertyTrack &before, const PropertyTrack &after,
                      const QString &text = {}, int mergeId = -1);
    void undo() override;
    void redo() override;
    int id() const override { return m_mergeId; }
    bool mergeWith(const QUndoCommand *other) override;

private:
    UndoContext m_ctx;
    QString m_layerId;
    PropId m_prop;
    PropertyTrack m_before;
    PropertyTrack m_after;
    int m_mergeId = -1;
};

class SetLayerTimingCommand : public QUndoCommand {
public:
    SetLayerTimingCommand(UndoContext ctx, const QString &layerId,
                          double oldStart, double oldDur,
                          double newStart, double newDur,
                          const QString &text = {});
    void undo() override;
    void redo() override;

private:
    UndoContext m_ctx;
    QString m_layerId;
    double m_oldStart, m_oldDur;
    double m_newStart, m_newDur;
};

class ModifyEffectCommand : public QUndoCommand {
public:
    ModifyEffectCommand(UndoContext ctx, const QString &layerId,
                        const LayerEffects &before, const LayerEffects &after,
                        const QString &text = {});
    void undo() override;
    void redo() override;

private:
    UndoContext m_ctx;
    QString m_layerId;
    LayerEffects m_before;
    LayerEffects m_after;
};

class LayerSnapshotCommand : public QUndoCommand {
public:
    LayerSnapshotCommand(UndoContext ctx, const QString &layerId,
                         const Layer &before, const Layer &after,
                         const QString &text = {}, int mergeId = -1);
    void undo() override;
    void redo() override;
    int id() const override { return m_mergeId; }
    bool mergeWith(const QUndoCommand *other) override;

private:
    UndoContext m_ctx;
    QString m_layerId;
    Layer m_before;
    Layer m_after;
    int m_mergeId = -1;
};

class CompSettingsCommand : public QUndoCommand {
public:
    CompSettingsCommand(UndoContext ctx, const CompSettings &before, const CompSettings &after);
    void undo() override;
    void redo() override;

private:
    UndoContext m_ctx;
    CompSettings m_before;
    CompSettings m_after;
};

class ReplaceProjectCommand : public QUndoCommand {
public:
    ReplaceProjectCommand(UndoContext ctx, const MotionProject &before, const MotionProject &after,
                          const QString &text = {});
    void undo() override;
    void redo() override;

private:
    UndoContext m_ctx;
    MotionProject m_before;
    MotionProject m_after;
    QString m_prevSel;
    QString m_nextSel;
};

// Convenience helpers for Keyframe add/remove/move & Easing curve edits (all routed through LayerSnapshotCommand / LayerTrackCommand)
QUndoCommand *makeToggleKeyframeCommand(UndoContext ctx, const QString &layerId, PropId prop, double time, EasingType easing);
QUndoCommand *makeMoveKeyframeCommand(UndoContext ctx, const QString &layerId, PropId prop, int keyIndex, double newTime, double newValue);
QUndoCommand *makeChangeEasingCommand(UndoContext ctx, const QString &layerId, double nearTime,
                                      EasingType easing, double c1x, double c1y, double c2x, double c2y);

} // namespace omamotion
