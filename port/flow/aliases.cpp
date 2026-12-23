/**
 * @file
 * Joins functions that the decompiled files know by different names.
 *
 * Each file declares only what it uses of a class, so one class of the original can have several names. In the
 * original all names of a pair are the same function. Here the linker joins them. `decomp/tests/test_links.py` checks
 * every pair against the original.
 */
/**
 * Has the linker use the function `real` wherever `name` is called and has no body. Both are names as the compiler
 * writes them.
 */
#define SAME(name,real) __pragma(comment(linker,"/alternatename:" name "=" real))
SAME("?Stages@@YAPAUStageSet@@XZ","?Tune@@YAPAVCTuneGameManager@@XZ")
SAME("?Find@StageSet@@QAEPAVJudge@@I@Z","?Find@CTuneGameManager@@QAEPAVJudge@@I@Z")
SAME("?Score@StageSet@@QAEPAVScoreState@@I@Z","?Score@CTuneGameManager@@QAEPAVScoreState@@I@Z")
SAME("?View@StageSet@@QAEAAUViewPoint@@XZ","?View@CTuneGameManager@@QAEAAUViewPoint@@XZ")
SAME("?Here@StageSet@@QAEAAUVec3@@XZ","?Here@CTuneGameManager@@QAEAAUVec3@@XZ")
SAME("?Before@StageSet@@QAEAAUVec3@@XZ","?Before@CTuneGameManager@@QAEAAUVec3@@XZ")
SAME("?TheTimer@@YAPAUFrameTimer@@XZ","?AppTimer@@YAPAVCAppTimerSystem@@XZ")
SAME("?Clock@@YAPAUTimeStep@@XZ","?AppTimer@@YAPAVCAppTimerSystem@@XZ")
SAME("?Seconds@TimeStep@@QAEMXZ","?Seconds@CAppTimerSystem@@QAEMXZ")
SAME("?Seconds@FrameTimer@@QAEMXZ","?Seconds@CAppTimerSystem@@QAEMXZ")
SAME("?Delta@CAppTimerSystem@@QAEMXZ","?Seconds@CAppTimerSystem@@QAEMXZ")
SAME("?IsAllowed@CNesysCommTask@@QAE_NXZ","?HasNoMiss@ScoreState@@QAE_NXZ")
SAME("?BeginJackets@@YAXPAUIDirect3DDevice9@@@Z","?BeginSongPicture@@YAXPAUIDirect3DDevice9@@@Z")
SAME("?EndJackets@@YAXPAUIDirect3DDevice9@@@Z","?EndSongPicture@@YAXPAUIDirect3DDevice9@@@Z")
SAME("?Draw@JacketPicture@@QAEXPAUIDirect3DDevice9@@HMMMMM_N@Z","?Draw@CSelectMusicInformation@@QAEXPAUIDirect3DDevice9@@HMMMMM_N@Z")
SAME("?DrawReady@JacketPicture@@QAEXPAUIDirect3DDevice9@@HMMMMMH@Z","?DrawReady@CSelectMusicInformation@@QAEXPAUIDirect3DDevice9@@HMMMMM_N@Z")
SAME("?NavigatorOfGame@@YAPAVNavigatorState@@XZ","?Talker@@YAPAVNavigatorWindow@@XZ")
SAME("?TheNavigator@@YAPAVNavigatorView@@XZ","?Talker@@YAPAVNavigatorWindow@@XZ")
SAME("?Talk@NavigatorView@@QAEXXZ","?Talk@NavigatorWindow@@QAEXXZ")
SAME("?StopTalking@NavigatorView@@QAEXXZ","?StopTalking@NavigatorWindow@@QAEXXZ")
SAME("?SetFace@NavigatorView@@QAEXH@Z","?SetFace@NavigatorWindow@@QAEXH@Z")
SAME("?Begin@NavigatorState@@QAEXXZ","?Begin@NavigatorWindow@@QAEXXZ")
SAME("?Reset@NavigatorState@@QAEXXZ","?Reset@NavigatorWindow@@QAEXXZ")
SAME("?Load@NavigatorState@@QAE_NH@Z","?Load@NavigatorWindow@@QAE_NH@Z")
SAME("?Choose@NavigatorState@@QAE_NH_N@Z","?Choose@NavigatorWindow@@QAE_NH_N@Z")
SAME("?OwnedMessages@PanelSession@@QAEXPAV?$vector@HV?$allocator@H@std@@@std@@@Z","?ListMessages@CNesysCommTask@@QAEXPAV?$vector@HV?$allocator@H@std@@@std@@@Z")
SAME("?Name@PanelPlayer@@QAEPBDXZ","?Name@CPlayerData@@QAEPBDXZ")
// Machines linked for versus play: one object, answered in offline.cpp.
SAME("?LinkUp@@YAPAVLinkSetup@@XZ","?Link@@YAPAVLinkPlay@@XZ")
SAME("?Hall@@YAPAVHallLink@@XZ","?Link@@YAPAVLinkPlay@@XZ")
SAME("?LinkedGame@@YAPAVLinkSelect@@XZ","?Link@@YAPAVLinkPlay@@XZ")
SAME("?LinkedMachines@@YAPAVLinkChoices@@XZ","?Link@@YAPAVLinkPlay@@XZ")
SAME("?LinkedMachines@@YAPAVLinkedGroup@@XZ","?Link@@YAPAVLinkPlay@@XZ")
SAME("?Role@LinkChoices@@QAEHXZ","?Role@LinkPlay@@QAEHXZ")
SAME("?Reach@LinkSetup@@QAEHH@Z","?Reach@LinkPlay@@QAEHH@Z")
SAME("?AllReached@LinkSetup@@QAEHH@Z","?AllReached@LinkPlay@@QAEHH@Z")
// The network service.
SAME("?ThisMachine@@YAPAUMachine@@XZ","?Network@@YAPAVNetworkManager@@XZ")
SAME("?NetFiles@@YAPAVNetworkFiles@@XZ","?Network@@YAPAVNetworkManager@@XZ")
// The log and the window size come from the same object.
SAME("?Logger@@YAPAVTuneLog@@XZ","?Window@@YAPAUMainWindow@@XZ")
