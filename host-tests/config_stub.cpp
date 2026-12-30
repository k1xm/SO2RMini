#include "Configuration.h"
Configuration ConfigurationDefaults() { return {1,2,0,0,1,0,0,0,{20,0,0,0,50,50,0,0,1,2,0,0,5,94}}; }
static Configuration config = {1,2,0,0,1,0,1,0,{20,0,0,0,50,50,0,0,1,0,0,0,5,94}};
static Configuration saved = config;
static PaddleProfile active;
static PaddleProfile custom[2];
static uint8_t selected=2;
static uint8_t startup=2;
static uint16_t revision;
struct Init { Init() { ProfileFactory(2,active); custom[0]=custom[1]=active; } } init;
Configuration ConfigurationGet() { return config; }
void ConfigurationSet(Configuration value) { config = value; }
void ConfigurationSave() { saved=config; startup=selected; }
Configuration ConfigurationStored() { return saved; }
bool ConfigurationSaved() { return true; }
const PaddleProfile& ActiveProfile() { return active; }
uint8_t SelectedProfile() { return selected; }
uint8_t StartupProfile() { return startup; }
void SaveProfileSelection() { startup=selected; }
uint16_t ProfileRevision() { return revision; }
bool StoredProfile(uint8_t id,PaddleProfile& p) { if(id<2) { p=custom[id]; return true; } return ProfileFactory(id,p); }
bool SelectProfile(uint8_t id) { if(!StoredProfile(id,active)) return false; selected=id; ++revision; PaddleRestoreSwitch(active.switchpoint); return true; }
bool EditProfile(uint8_t id,int32_t v) { if(!ProfileSet(active,id,v)) return false; ++revision; if(!id) PaddleRestoreSwitch(active.switchpoint); return true; }
bool SaveProfile(uint8_t id) { if(id>=2) return false; custom[id]=active; return true; }
void ResetProfiles() { SelectProfile(2); SaveProfile(0); SaveProfile(1); }
