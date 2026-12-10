/**
 * 그루브 목록을 관리합니다.
 *
 * 목록은 엔진의 기본 그루브와 앱 데이터 폴더의 내 그루브입니다.
 * 내 그루브는 InitialDAW/Grooves/<이름>.json에 저장합니다.
 */
#pragma once

#include "composition/Groove.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace daw
{

/**
 * 기본 그루브와 폴더의 그루브 목록을 반환합니다.
 *
 * 기본 그루브 다음에 폴더의 그루브를 이름 순서로 놓습니다.
 * 폴더가 비어 있으면 기본 그루브만 반환합니다.
 */
std::vector<mr::Groove> availableGrooves (const juce::File& folder);

/**
 * 그루브를 이름으로 저장합니다.
 *
 * 같은 이름의 그루브가 있으면 덮어씁니다.
 */
bool saveGroove (const juce::File& folder, mr::Groove groove, const juce::String& name, juce::String& error);

/**
 * 그루브의 화면 이름을 반환합니다.
 *
 * 기본 그루브는 한국어 이름이고 내 그루브는 저장한 이름입니다.
 */
juce::String grooveName (const mr::Groove& groove);

} // namespace daw
