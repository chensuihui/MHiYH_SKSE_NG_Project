#include "MMTYH/LinkedRefs.h"

#include "MMTYH/Database.h"

namespace
{
    constexpr auto kPluginFileName = "MHiYH.esl";
    constexpr RE::FormID kHomeKeywordID = 0x801;
    constexpr RE::FormID kSleepKeywordID = 0x802;
    constexpr RE::FormID kWorkKeywordID = 0x803;
    constexpr RE::FormID kGuardKeywordID = 0x804;
    constexpr RE::FormID kBreakfastKeywordID = 0x812;
    constexpr RE::FormID kLunchKeywordID = 0x813;
    constexpr RE::FormID kDinnerKeywordID = 0x814;

    RE::ExtraLinkedRef* GetOrCreateExtraLinkedRef(RE::TESObjectREFR* owner)
    {
        if (!owner) {
            return nullptr;
        }

        if (auto* existing = owner->extraList.GetByType<RE::ExtraLinkedRef>()) {
            return existing;
        }

        REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_ExtraLinkedRef[0] };
        auto* created = static_cast<RE::ExtraLinkedRef*>(
            RE::BSExtraData::Create(sizeof(RE::ExtraLinkedRef), vtable.address()));
        if (!created) {
            return nullptr;
        }

        owner->extraList.Add(created);
        return created;
    }

    void MarkExtraDataChanged(RE::TESObjectREFR* owner)
    {
        if (owner) {
            owner->AddChange(RE::TESObjectREFR::ChangeFlags::kGameOnlyExtra);
        }
    }

    RE::BGSKeyword* LookupKeyword(RE::FormID localFormID)
    {
        auto* dataHandler = RE::TESDataHandler::GetSingleton();
        return dataHandler ?
                   dataHandler->LookupForm<RE::BGSKeyword>(localFormID, kPluginFileName) :
                   nullptr;
    }
}

namespace MMTYH::LinkedRefs
{
    bool Set(
        RE::TESObjectREFR* owner,
        RE::BGSKeyword* keyword,
        RE::TESObjectREFR* target)
    {
        if (!owner || !keyword || !target) {
            return false;
        }

        auto* extra = GetOrCreateExtraLinkedRef(owner);
        if (!extra) {
            return false;
        }

        for (auto& linkedRef : extra->linkedRefs) {
            if (linkedRef.keyword == keyword) {
                linkedRef.refr = target;
                MarkExtraDataChanged(owner);
                return owner->GetLinkedRef(keyword) == target;
            }
        }

        extra->linkedRefs.push_back({ keyword, target });
        MarkExtraDataChanged(owner);
        return owner->GetLinkedRef(keyword) == target;
    }

    bool Clear(RE::TESObjectREFR* owner, RE::BGSKeyword* keyword)
    {
        if (!owner || !keyword) {
            return false;
        }

        auto* extra = owner->extraList.GetByType<RE::ExtraLinkedRef>();
        if (!extra) {
            return true;
        }

        bool found = false;
        for (auto& linkedRef : extra->linkedRefs) {
            if (linkedRef.keyword == keyword) {
                linkedRef.refr = nullptr;
                found = true;
            }
        }

        if (found) {
            MarkExtraDataChanged(owner);
        }
        return owner->GetLinkedRef(keyword) == nullptr;
    }

    void RepairAll()
    {
        const std::array keywords{
            LookupKeyword(kHomeKeywordID),
            LookupKeyword(kSleepKeywordID),
            LookupKeyword(kWorkKeywordID),
            LookupKeyword(kGuardKeywordID),
            LookupKeyword(kBreakfastKeywordID),
            LookupKeyword(kLunchKeywordID),
            LookupKeyword(kDinnerKeywordID)
        };

        if (std::ranges::any_of(keywords, [](const auto* keyword) {
                return keyword == nullptr;
            })) {
            SKSE::log::warn(
                "Could not repair marker links because MHiYH.esl keywords are unavailable");
            return;
        }

        std::uint32_t repaired = 0;
        Database::GetSingleton().ForEachUsed(
            [&keywords, &repaired](const ActorData& data) {
                auto* actor = RE::TESForm::LookupByID<RE::Actor>(data.actorReferenceID);
                if (!actor) {
                    return;
                }

                const std::array markerIDs{
                    data.home.referenceID,
                    data.sleep.referenceID,
                    data.work.referenceID,
                    data.guard.referenceID,
                    data.breakfast.referenceID,
                    data.lunch.referenceID,
                    data.dinner.referenceID
                };

                bool actorRepaired = false;
                for (std::size_t index = 0; index < markerIDs.size(); ++index) {
                    if (markerIDs[index] == 0) {
                        continue;
                    }

                    auto* marker =
                        RE::TESForm::LookupByID<RE::TESObjectREFR>(markerIDs[index]);
                    actorRepaired |= Set(actor, keywords[index], marker);
                }

                if (actorRepaired) {
                    ++repaired;
                }
            });

        SKSE::log::info("Repaired marker links for {} registered actors", repaired);
    }
}
