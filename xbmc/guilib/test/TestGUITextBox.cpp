/*
 *  Copyright (C) 2026 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "ServiceBroker.h"
#include "guilib/GUIControlGroup.h"
#include "guilib/GUIMessage.h"
#include "guilib/GUIScrollBarControl.h"
#include "guilib/GUITextBox.h"
#include "guilib/GUITexture.h"
#include "guilib/GUIWindow.h"
#include "guilib/guiinfo/GUIInfoLabels.h"
#include "guilib/test/TestGUIStubs.h"
#include "utils/Variant.h"

#include <memory>
#include <tuple>

#include <gtest/gtest.h>

namespace
{
class TestTextBox : public CGUITextBox
{
public:
  explicit TestTextBox(int parentID = 0) : CGUITextBox(parentID, 1, 0, 0, 100, 100, CLabelInfo{}) {}

  void SetLongText()
  {
    const vecText line{'t', 'e', 'x', 't'};
    m_lines.assign(40, CGUIString(line.begin(), line.end(), true));
  }

  void SetScrolledState()
  {
    m_offset = 5;
    m_scrollOffset = 45;
    m_scrollSpeed = 0.05f;
    m_lastRenderTime = 1000;
    m_autoScrollDelayTime = 4000;
    if (m_autoScrollRepeatAnim)
      m_autoScrollRepeatAnim->QueueAnimation(ANIM_PROCESS_NORMAL);
  }

  void ExpectReset() const
  {
    EXPECT_EQ(0u, m_offset);
    EXPECT_FLOAT_EQ(0, m_scrollOffset);
    EXPECT_FLOAT_EQ(0, m_scrollSpeed);
    EXPECT_EQ(0u, m_lastRenderTime);
    EXPECT_EQ(0u, m_autoScrollDelayTime);
    if (m_autoScrollRepeatAnim)
    {
      EXPECT_EQ(ANIM_PROCESS_NONE, m_autoScrollRepeatAnim->GetProcess());
      EXPECT_EQ(ANIM_PROCESS_NONE, m_autoScrollRepeatAnim->GetQueuedProcess());
    }
  }

  void ExpectScrolledState() const
  {
    EXPECT_EQ(5u, m_offset);
    EXPECT_FLOAT_EQ(45, m_scrollOffset);
    EXPECT_FLOAT_EQ(0.05f, m_scrollSpeed);
    EXPECT_EQ(1000u, m_lastRenderTime);
    EXPECT_EQ(4000u, m_autoScrollDelayTime);
    if (m_autoScrollRepeatAnim)
      EXPECT_EQ(ANIM_PROCESS_NORMAL, m_autoScrollRepeatAnim->GetQueuedProcess());
  }
};

class TestWindow : public CGUIWindow
{
public:
  TestWindow() : CGUIWindow(5000, "") { DynamicResourceAlloc(false); }
  bool IsSoundEnabled() const override { return false; }
};

class TestTexture : public CGUITexture
{
public:
  TestTexture(float x, float y, float width, float height, const CTextureInfo& texture)
    : CGUITexture(x, y, width, height, texture)
  {
  }
  CGUITexture* Clone() const override { return new TestTexture(*this); }

protected:
  void Begin(KODI::UTILS::COLOR::Color color) override {}
  void Draw(float* x,
            float* y,
            float* z,
            const CRect& texture,
            const CRect& diffuse,
            int orientation) override
  {
  }
  void End() override {}
};

class TestGUITextBoxScrollbar : public testing::Test
{
protected:
  void SetUp() override
  {
    m_previousWinSystem = CServiceBroker::GetWinSystem();
    m_previousGUI = CServiceBroker::GetGUI();
    CServiceBroker::RegisterWinSystem(&m_winSystem);
    m_gui = std::make_unique<KODI::GUILIB::TEST::CTestGUIComponent>(
        KODI::GUILIB::TEST::CTestGUIComponent::InfoManager::WITH);
    CGUITexture::Register(
        [](float x, float y, float width, float height, const CTextureInfo& texture) -> CGUITexture*
        { return new TestTexture(x, y, width, height, texture); },
        [](const CRect&, KODI::UTILS::COLOR::Color, CTexture*, const CRect*, float, bool) {});
  }

  void TearDown() override
  {
    m_gui.reset();
    CServiceBroker::RegisterGUI(m_previousGUI);
    CServiceBroker::RegisterWinSystem(m_previousWinSystem);
  }

  std::tuple<TestWindow*, TestTextBox*, GUIScrollBarControl*> CreateControls()
  {
    auto* window = new TestWindow;
    CServiceBroker::GetGUI()->GetWindowManager().Add(window);
    auto* textbox = new TestTextBox(5000);
    textbox->SetLongText();
    textbox->SetResetOnLoad(true);
    textbox->SetPageControl(2);
    window->AddControl(textbox);
    auto* scrollbar =
        new GUIScrollBarControl(5000, 2, 100, 0, 10, 100, CTextureInfo{}, CTextureInfo{},
                                CTextureInfo{}, CTextureInfo{}, CTextureInfo{}, VERTICAL, true);
    window->AddControl(scrollbar);
    scrollbar->SetRange(10, 40);
    return {window, textbox, scrollbar};
  }

private:
  KODI::GUILIB::TEST::CTestWinSystem m_winSystem;
  CWinSystemBase* m_previousWinSystem{nullptr};
  CGUIComponent* m_previousGUI{nullptr};
  std::unique_ptr<KODI::GUILIB::TEST::CTestGUIComponent> m_gui;
};

class TestGUITextBoxHidden : public TestGUITextBoxScrollbar,
                             public testing::WithParamInterface<bool>
{
};

class TestGUITextBoxSharedRange : public TestGUITextBoxScrollbar,
                                  public testing::WithParamInterface<std::tuple<bool, int>>
{
};

class TestGUITextBoxConditions : public TestGUITextBoxScrollbar,
                                 public testing::WithParamInterface<std::tuple<bool, bool>>
{
};

class TestGUITextBoxDirectConditions : public TestGUITextBoxScrollbar,
                                       public testing::WithParamInterface<bool>
{
};

enum class ResetOnLoad
{
  Default,
  Disabled,
  Enabled,
};

class TestGUITextBox : public testing::TestWithParam<std::tuple<ResetOnLoad, bool>>
{
protected:
  void Configure(CGUITextBox& textbox) const
  {
    const auto [resetOnLoad, autoScroll] = GetParam();
    if (resetOnLoad != ResetOnLoad::Default)
      textbox.SetResetOnLoad(resetOnLoad == ResetOnLoad::Enabled);
    if (autoScroll)
      textbox.SetAutoScrolling(3000, 200, 5000);
  }
};
} // namespace

TEST_P(TestGUITextBox, ReopeningCachedWindowResetsScrollingOnlyWhenEnabled)
{
  CGUIControlGroup group;
  auto* textbox = new TestTextBox;
  group.AddControl(textbox);
  Configure(*textbox);

  // Reuse the same control without changing its text or freeing resources.
  for (int open = 0; open < 2; ++open)
  {
    textbox->SetScrolledState();
    group.SetInitialVisibility();
    group.QueueAnimation(ANIM_TYPE_WINDOW_OPEN);
    if (std::get<0>(GetParam()) == ResetOnLoad::Enabled)
      textbox->ExpectReset();
    else
      textbox->ExpectScrolledState();
  }
}

TEST_P(TestGUITextBox, ClonePreservesResetOnLoadSetting)
{
  TestTextBox original;
  Configure(original);
  original.SetLongText();
  std::unique_ptr<CGUITextBox> clone(original.Clone());

  clone->Scroll(20);
  ASSERT_TRUE(clone->GetCondition(CONTAINER_HAS_PREVIOUS, 0));
  clone->SetInitialVisibility();
  clone->QueueAnimation(ANIM_TYPE_WINDOW_OPEN);
  EXPECT_EQ(std::get<0>(GetParam()) != ResetOnLoad::Enabled,
            clone->GetCondition(CONTAINER_HAS_PREVIOUS, 0));
}

INSTANTIATE_TEST_SUITE_P(ManualAndAutoScroll,
                         TestGUITextBox,
                         testing::Combine(testing::Values(ResetOnLoad::Default,
                                                          ResetOnLoad::Disabled,
                                                          ResetOnLoad::Enabled),
                                          testing::Bool()));

TEST_F(TestGUITextBoxScrollbar, PageDownBeforeFirstFrameUsesResetPosition)
{
  constexpr int windowID = 5000;
  constexpr int scrollbarID = 2;
  auto* window = new CGUIWindow(windowID, "");
  ASSERT_TRUE(CServiceBroker::GetGUI()->GetWindowManager().Add(window));
  auto* textbox = new TestTextBox(windowID);
  textbox->SetLongText();
  textbox->SetResetOnLoad(true);
  textbox->SetPageControl(scrollbarID);
  window->AddControl(textbox);
  auto* scrollbar = new GUIScrollBarControl(windowID, scrollbarID, 100, 0, 10, 100, CTextureInfo{},
                                            CTextureInfo{}, CTextureInfo{}, CTextureInfo{},
                                            CTextureInfo{}, VERTICAL, true);
  window->AddControl(scrollbar);
  scrollbar->SetRange(10, 40);

  for (int open = 0; open < 2; ++open)
  {
    textbox->Scroll(20);
    scrollbar->SetValue(20);
    window->SetInitialVisibility();
    window->QueueAnimation(ANIM_TYPE_WINDOW_OPEN);
    EXPECT_EQ("0/40", scrollbar->GetDescription());
    textbox->ExpectReset();

    // An onload page action can arrive before the first Process() call.
    CGUIMessage pageDown(GUI_MSG_PAGE_DOWN, windowID, scrollbarID);
    ASSERT_TRUE(window->OnMessage(pageDown));
    EXPECT_EQ("10/40", scrollbar->GetDescription());
    EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
  }
}

TEST_P(TestGUITextBoxHidden, HiddenTextboxPreservesSharedScrollbarAndIgnoresStalePages)
{
  const auto [window, textbox, scrollbar] = CreateControls();
  CGUIControl* hidden = textbox;
  if (GetParam())
  {
    ASSERT_TRUE(window->RemoveControl(textbox));
    auto* group = new CGUIControlGroup(5000, 3, 0, 0, 100, 100);
    group->AddControl(textbox);
    window->AddControl(group);
    hidden = group;
  }
  hidden->SetVisible(false);
  textbox->Scroll(20);
  scrollbar->SetValue(20);
  CGUIMessage init(GUI_MSG_WINDOW_INIT, 0, 0);
  ASSERT_TRUE(window->OnMessage(init));
  EXPECT_EQ("20/40", scrollbar->GetDescription());
  textbox->ExpectReset();

  CGUIMessage pageDown(GUI_MSG_PAGE_DOWN, 5000, 2);
  ASSERT_TRUE(window->OnMessage(pageDown));
  EXPECT_EQ("30/40", scrollbar->GetDescription());
  textbox->ExpectReset();

  hidden->SetVisible(true);
  CDirtyRegionList dirty;
  textbox->Process(1000, dirty);
  EXPECT_EQ("0/40", scrollbar->GetDescription());
  ASSERT_TRUE(window->OnMessage(pageDown));
  EXPECT_EQ("10/40", scrollbar->GetDescription());
  EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
}

INSTANTIATE_TEST_SUITE_P(SelfOrParent, TestGUITextBoxHidden, testing::Bool());

TEST_F(TestGUITextBoxScrollbar, PluginRefreshPreservesScrollingButRetainedWindowReopenResets)
{
  const auto [window, textbox, scrollbar] = CreateControls();
  CGUIMessage init(GUI_MSG_WINDOW_INIT, 0, 0);
  ASSERT_TRUE(window->OnMessage(init));
  CGUIMessage pageDown(GUI_MSG_PAGE_DOWN, 5000, 2);
  ASSERT_TRUE(window->OnMessage(pageDown));
  ASSERT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));

  // Plugin refresh repeats visibility initialization without reopening the window.
  window->SetInitialVisibility();
  window->SetInitialVisibility();
  EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
  EXPECT_EQ("10/40", scrollbar->GetDescription());
  textbox->SetScrolledState();
  window->SetInitialVisibility();
  textbox->ExpectScrolledState();

  CGUIMessage deinit(GUI_MSG_WINDOW_DEINIT, 0, 0);
  ASSERT_TRUE(window->OnMessage(deinit));
  ASSERT_TRUE(window->OnMessage(init));
  textbox->ExpectReset();
  EXPECT_EQ("0/40", scrollbar->GetDescription());
}

TEST_F(TestGUITextBoxScrollbar, MessageDrivenShowAcceptsPagingBeforeFirstProcess)
{
  const auto [window, textbox, scrollbar] = CreateControls();
  textbox->SetVisible(false);
  textbox->Scroll(20);
  scrollbar->SetValue(20);
  CGUIMessage init(GUI_MSG_WINDOW_INIT, 0, 0);
  ASSERT_TRUE(window->OnMessage(init));
  EXPECT_EQ("20/40", scrollbar->GetDescription());
  textbox->ExpectReset();

  CGUIMessage show(GUI_MSG_VISIBLE, 5000, textbox->GetID());
  ASSERT_TRUE(window->OnMessage(show));
  EXPECT_EQ("0/40", scrollbar->GetDescription());
  CGUIMessage pageDown(GUI_MSG_PAGE_DOWN, 5000, 2);
  ASSERT_TRUE(window->OnMessage(pageDown));
  EXPECT_EQ("10/40", scrollbar->GetDescription());
  EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));

  CDirtyRegionList dirty;
  textbox->Process(1000, dirty);
  EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
  textbox->Process(1201, dirty);
  EXPECT_EQ("10/40", scrollbar->GetDescription());
  EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
}

TEST_F(TestGUITextBoxScrollbar, ShowingParentGroupAcceptsPagingBeforeFirstProcess)
{
  const auto [window, textbox, scrollbar] = CreateControls();
  ASSERT_TRUE(window->RemoveControl(textbox));
  auto* parent = new CGUIControlGroup(5000, 3, 0, 0, 100, 100);
  auto* nested = new CGUIControlGroup(5000, 4, 0, 0, 100, 100);
  nested->AddControl(textbox);
  parent->AddControl(nested);
  window->AddControl(parent);
  parent->SetVisible(false);
  textbox->Scroll(20);
  scrollbar->SetValue(20);
  CGUIMessage init(GUI_MSG_WINDOW_INIT, 0, 0);
  ASSERT_TRUE(window->OnMessage(init));
  EXPECT_EQ("20/40", scrollbar->GetDescription());

  CGUIMessage show(GUI_MSG_VISIBLE, 5000, parent->GetID());
  ASSERT_TRUE(window->OnMessage(show));
  EXPECT_EQ("0/40", scrollbar->GetDescription());
  CGUIMessage pageDown(GUI_MSG_PAGE_DOWN, 5000, 2);
  ASSERT_TRUE(window->OnMessage(pageDown));
  EXPECT_EQ("10/40", scrollbar->GetDescription());
  EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
  CDirtyRegionList dirty;
  textbox->Process(1000, dirty);
  textbox->Process(1201, dirty);
  EXPECT_EQ("10/40", scrollbar->GetDescription());
  EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
}

TEST_P(TestGUITextBoxSharedRange, ShowingTextboxRestoresSharedRangeOnEveryShow)
{
  const auto [resetOnLoad, otherItemCount] = GetParam();
  const auto [window, textbox, scrollbar] = CreateControls();
  textbox->SetResetOnLoad(resetOnLoad);
  textbox->SetVisible(false);
  CGUIMessage init(GUI_MSG_WINDOW_INIT, 0, 0);
  ASSERT_TRUE(window->OnMessage(init));
  for (int showCount = 0; showCount < 2; ++showCount)
  {
    CGUIMessage hide(GUI_MSG_HIDDEN, 5000, textbox->GetID());
    ASSERT_TRUE(window->OnMessage(hide));
    scrollbar->SetRange(25, otherItemCount);
    CGUIMessage show(GUI_MSG_VISIBLE, 5000, textbox->GetID());
    ASSERT_TRUE(window->OnMessage(show));
    EXPECT_EQ(showCount == 0 ? "0/40" : "10/40", scrollbar->GetDescription());
    CGUIMessage pageDown(GUI_MSG_PAGE_DOWN, 5000, 2);
    ASSERT_TRUE(window->OnMessage(pageDown));
    EXPECT_EQ(showCount == 0 ? "10/40" : "20/40", scrollbar->GetDescription());
    EXPECT_EQ(showCount == 0 ? "2" : "3", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
  }
}

INSTANTIATE_TEST_SUITE_P(ResetEnabledOrDisabled,
                         TestGUITextBoxSharedRange,
                         testing::Combine(testing::Bool(), testing::Values(5, 100)));

TEST_F(TestGUITextBoxScrollbar, CachedWindowOpenRestoresRangeBeforeOnloadPaging)
{
  const auto [window, textbox, scrollbar] = CreateControls();
  CGUIMessage init(GUI_MSG_WINDOW_INIT, 0, 0);
  ASSERT_TRUE(window->OnMessage(init));
  CGUIMessage deinit(GUI_MSG_WINDOW_DEINIT, 0, 0);
  ASSERT_TRUE(window->OnMessage(deinit));
  scrollbar->SetRange(10, 5);
  ASSERT_TRUE(window->OnMessage(init));
  EXPECT_EQ("0/40", scrollbar->GetDescription());
  CGUIMessage pageDown(GUI_MSG_PAGE_DOWN, 5000, 2);
  ASSERT_TRUE(window->OnMessage(pageDown));
  EXPECT_EQ("10/40", scrollbar->GetDescription());
  EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
}

TEST_P(TestGUITextBoxConditions, ParentShowUsesSameFrameVisibilityConditions)
{
  const auto [conditionOnParent, initiallyVisible] = GetParam();
  const auto [window, textbox, scrollbar] = CreateControls();
  ASSERT_TRUE(window->RemoveControl(textbox));
  auto* group = new CGUIControlGroup(5000, 3, 0, 0, 100, 100);
  auto* nested = new CGUIControlGroup(5000, 4, 0, 0, 100, 100);
  nested->AddControl(textbox);
  group->AddControl(nested);
  window->AddControl(group);
  group->SetVisible(false);
  CGUIControl* conditional = conditionOnParent ? static_cast<CGUIControl*>(nested) : textbox;
  window->SetProperty("showtextbox", initiallyVisible ? "true" : "false");
  conditional->SetVisibleCondition("String.IsEqual(Window.Property(showtextbox),true)");
  CGUIMessage init(GUI_MSG_WINDOW_INIT, 0, 0);
  ASSERT_TRUE(window->OnMessage(init));
  ASSERT_EQ(initiallyVisible, conditional->IsVisible());

  // Change the condition in the same frame, without invalidating the info cache.
  window->SetProperty("showtextbox", initiallyVisible ? "false" : "true");
  ASSERT_EQ(initiallyVisible, conditional->IsVisible());
  scrollbar->SetRange(25, 100);
  scrollbar->SetValue(20);
  CGUIMessage show(GUI_MSG_VISIBLE, 5000, group->GetID());
  ASSERT_TRUE(window->OnMessage(show));
  EXPECT_EQ(initiallyVisible ? "20/100" : "0/40", scrollbar->GetDescription());
  CGUIMessage pageDown(GUI_MSG_PAGE_DOWN, 5000, 2);
  ASSERT_TRUE(window->OnMessage(pageDown));
  EXPECT_EQ(initiallyVisible ? "45/100" : "10/40", scrollbar->GetDescription());
  if (initiallyVisible)
    textbox->ExpectReset();
  else
    EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
}

INSTANTIATE_TEST_SUITE_P(TextboxOrAncestor,
                         TestGUITextBoxConditions,
                         testing::Combine(testing::Bool(), testing::Bool()));

TEST_P(TestGUITextBoxDirectConditions, DirectShowUsesSameFrameVisibilityCondition)
{
  const bool initiallyVisible = GetParam();
  const auto [window, textbox, scrollbar] = CreateControls();
  textbox->SetVisible(false);
  window->SetProperty("showtextbox", initiallyVisible ? "true" : "false");
  textbox->SetVisibleCondition("String.IsEqual(Window.Property(showtextbox),true)");
  CGUIMessage init(GUI_MSG_WINDOW_INIT, 0, 0);
  ASSERT_TRUE(window->OnMessage(init));

  window->SetProperty("showtextbox", initiallyVisible ? "false" : "true");
  scrollbar->SetRange(25, 100);
  scrollbar->SetValue(20);
  CGUIMessage show(GUI_MSG_VISIBLE, 5000, textbox->GetID());
  ASSERT_TRUE(window->OnMessage(show));
  EXPECT_EQ(initiallyVisible ? "20/100" : "0/40", scrollbar->GetDescription());
  CGUIMessage pageDown(GUI_MSG_PAGE_DOWN, 5000, 2);
  ASSERT_TRUE(window->OnMessage(pageDown));
  EXPECT_EQ(initiallyVisible ? "45/100" : "10/40", scrollbar->GetDescription());
  if (initiallyVisible)
    textbox->ExpectReset();
  else
    EXPECT_EQ("2", textbox->GetLabel(CONTAINER_CURRENT_PAGE));
}

INSTANTIATE_TEST_SUITE_P(ConditionBecomesVisibleOrHidden,
                         TestGUITextBoxDirectConditions,
                         testing::Bool());
