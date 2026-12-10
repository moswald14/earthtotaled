#include "Modules/ModuleManager.h"
#include "ETLoading.h"
class FEarthGame : public FDefaultGameModuleImpl {
public:
    void StartupModule() override {ETLoading::Install();}
    void ShutdownModule() override {ETLoading::Remove();}
};
IMPLEMENT_PRIMARY_GAME_MODULE(FEarthGame, EARTHtotaled, "EARTHtotaled");
