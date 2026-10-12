#pragma once

class GeneralEventListener {
public:
  virtual ~GeneralEventListener() = default;

  virtual void onStatusUpdateRequested() {}
  virtual void onTelemetryUpdateRequested() {}
  virtual void onRestartRequested() {}
};
