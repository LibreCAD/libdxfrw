namespace {
namespace mlineLtypeAppIdXdataControls {
struct LateFourthAppIdMutation:dx_iface {
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto& app:cData->appIds)if(app.name==fourthAppName) {
            app.name="MUTATED_FOURTH_LTYPE_APPID";mutated=true;break;
        }
    }
};

struct LateFifthAppIdMutation:dx_iface {
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto& app:cData->appIds)if(app.name==fifthAppName) {
            app.name="MUTATED_FIFTH_LTYPE_APPID";mutated=true;break;
        }
    }
};

struct LateSixthAppIdMutation:dx_iface {
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto& app:cData->appIds)if(app.name==sixthAppName) {
            app.name="MUTATED_SIXTH_LTYPE_APPID";mutated=true;break;
        }
    }
};

struct LateSeventhAppIdMutation:dx_iface {
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto& app:cData->appIds)if(app.name==seventhAppName) {
            app.name="MUTATED_SEVENTH_LTYPE_APPID";mutated=true;break;
        }
    }
};

struct LateEighthAppIdMutation:dx_iface {
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto& app:cData->appIds)if(app.name==eighthAppName) {
            app.name="MUTATED_EIGHTH_LTYPE_APPID";mutated=true;break;
        }
    }
};

struct LateNamedAppIdMutation:dx_iface {
    explicit LateNamedAppIdMutation(std::string targetName)
        : target(std::move(targetName)) {}
    std::string target;
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto& app:cData->appIds)if(app.name==target) {
            app.name="MUTATED_HIGH_CARDINALITY_LTYPE_APPID";
            mutated=true;break;
        }
    }
};

struct LateXdataEntityMutation:dx_iface {
    bool armed{true},mutated{false};
    std::uint32_t sourceHandle{static_cast<std::uint32_t>(
        std::stoul(referencedLineHandle,nullptr,16))};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData||!cData->mBlock)return;
        for(DRW_Entity* entity:cData->mBlock->ent) {
            if(entity!=nullptr&&entity->handle==sourceHandle) {
                entity->handle=0xA901u;mutated=true;break;
            }
        }
    }
};

struct LateXdataInsertNameMutation:dx_iface {
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData||!cData->mBlock)return;
        for(DRW_Entity* entity:cData->mBlock->ent) {
            if(entity==nullptr||entity->eType!=DRW::INSERT
        ||entity->handle!=0xA902u)continue;
            auto* insert=dynamic_cast<DRW_Insert*>(entity);
            if(insert==nullptr)return;
            insert->name="MUTATED_INSERT_TARGET";
            mutated=true;return;
        }
    }
};

struct LateBlockXdataInsertNameMutation:dx_iface {
    std::string blockName{"AuthorityBlock"};
    std::uint32_t sourceHandle{0u};
    std::string replacementName{"MUTATED_INSERT_TARGET"};
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto* block:cData->blocks) {
            if(block==nullptr||block->name!=blockName)continue;
            for(DRW_Entity* entity:block->ent) {
                if(entity==nullptr||entity->eType!=DRW::INSERT
                    ||entity->handle!=sourceHandle)continue;
                auto* insert=dynamic_cast<DRW_Insert*>(entity);
                if(insert==nullptr)return;
                insert->name=replacementName;
                mutated=true;return;
            }
        }
    }
};

struct LateBlockXdataLineMutation:dx_iface {
    explicit LateBlockXdataLineMutation(
            std::string blockName="AuthorityBlock",
            std::uint32_t targetHandle=0xA900u,
            std::uint32_t replacementHandle=0xA901u,
            DRW::ETYPE targetType=DRW::LINE)
        :targetBlock(std::move(blockName)),sourceHandle(targetHandle),
         mutatedHandle(replacementHandle),entityType(targetType) {}
    std::string targetBlock;
    std::uint32_t sourceHandle{0u},mutatedHandle{0u};
    DRW::ETYPE entityType{DRW::LINE};
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto* block:cData->blocks) {
            if(block==nullptr||block->name!=targetBlock)continue;
            for(DRW_Entity* entity:block->ent)
                if(entity!=nullptr&&entity->eType==entityType
                    &&entity->handle==sourceHandle) {
                    entity->handle=mutatedHandle;mutated=true;return;
                }
        }
    }
};
}
}
