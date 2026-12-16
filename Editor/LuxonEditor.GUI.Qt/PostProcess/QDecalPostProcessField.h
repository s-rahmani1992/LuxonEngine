#pragma once

#include <QWidget>
#include <EngineAPI.h>
#include <Core/PostProcess.h>

class QDecalPostProcessField : public QWidget
{
	Q_OBJECT

public:
	QDecalPostProcessField(QWidget* parent, const QString& fieldName, LuxonEngine::DecalPostProcess* decal);
	~QDecalPostProcessField();

Q_SIGNALS:
	void ValueChanged(LuxonEngine::DecalPostProcess* newDecal);
};
