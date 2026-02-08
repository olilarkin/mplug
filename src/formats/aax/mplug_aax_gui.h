#pragma once

#include "mplug_aax_adapter.h"

#include "AAX_CEffectGUI.h"
#include "AAX_IViewContainer.h"

namespace mplug::aax
{

template<Plugin PluginType>
class AaxEffectGUI : public AAX_CEffectGUI
{
public:
  static AAX_IEffectGUI* AAX_CALLBACK Create()
  {
    return new AaxEffectGUI<PluginType>();
  }

  AAX_Result GetViewSize(AAX_Point* oViewSize) const override
  {
    if constexpr (hasEditor<PluginType>())
    {
      const auto size = defaultEditorSize<PluginType>();
      oViewSize->horz = static_cast<float>(size.width);
      oViewSize->vert = static_cast<float>(size.height);
      return AAX_SUCCESS;
    }
    return AAX_ERROR_UNIMPLEMENTED;
  }

protected:
  void CreateViewContents() override
  {
    // Get adapter pointer for access to plugin instance
    mAdapter = dynamic_cast<AaxAdapter<PluginType>*>(GetEffectParameters());
  }

  void CreateViewContainer() override
  {
    if constexpr (hasEditor<PluginType>())
    {
      if (!mAdapter)
      {
        return;
      }

      AAX_IViewContainer* viewContainer = GetViewContainer();
      if (!viewContainer)
      {
        return;
      }

      void* parentView = viewContainer->GetPtr();
      WindowType windowType = WindowType::Unknown;

#if defined(__APPLE__)
      windowType = WindowType::Cocoa;
#elif defined(_WIN32)
      windowType = WindowType::Win32;
#endif

      if (parentView && windowType != WindowType::Unknown)
      {
        mEditorView = mAdapter->getPlugin().createEditor(parentView, windowType);
      }
    }
  }

  void DeleteViewContainer() override
  {
    if constexpr (hasEditor<PluginType>())
    {
      if (mAdapter && mEditorView)
      {
        mAdapter->getPlugin().destroyEditor();
        mEditorView = nullptr;
      }
    }
  }

private:
  AaxAdapter<PluginType>* mAdapter = nullptr;
  void* mEditorView = nullptr;
};

}  // namespace mplug::aax
