EXTERN g_winmm_procs:QWORD

.code
PUBLIC Proxy_mciExecute
Proxy_mciExecute PROC
    jmp qword ptr [g_winmm_procs + 0]
Proxy_mciExecute ENDP
PUBLIC Proxy_CloseDriver
Proxy_CloseDriver PROC
    jmp qword ptr [g_winmm_procs + 8]
Proxy_CloseDriver ENDP
PUBLIC Proxy_DefDriverProc
Proxy_DefDriverProc PROC
    jmp qword ptr [g_winmm_procs + 16]
Proxy_DefDriverProc ENDP
PUBLIC Proxy_DriverCallback
Proxy_DriverCallback PROC
    jmp qword ptr [g_winmm_procs + 24]
Proxy_DriverCallback ENDP
PUBLIC Proxy_DrvGetModuleHandle
Proxy_DrvGetModuleHandle PROC
    jmp qword ptr [g_winmm_procs + 32]
Proxy_DrvGetModuleHandle ENDP
PUBLIC Proxy_GetDriverModuleHandle
Proxy_GetDriverModuleHandle PROC
    jmp qword ptr [g_winmm_procs + 40]
Proxy_GetDriverModuleHandle ENDP
PUBLIC Proxy_OpenDriver
Proxy_OpenDriver PROC
    jmp qword ptr [g_winmm_procs + 48]
Proxy_OpenDriver ENDP
PUBLIC Proxy_PlaySound
Proxy_PlaySound PROC
    jmp qword ptr [g_winmm_procs + 56]
Proxy_PlaySound ENDP
PUBLIC Proxy_PlaySoundA
Proxy_PlaySoundA PROC
    jmp qword ptr [g_winmm_procs + 64]
Proxy_PlaySoundA ENDP
PUBLIC Proxy_PlaySoundW
Proxy_PlaySoundW PROC
    jmp qword ptr [g_winmm_procs + 72]
Proxy_PlaySoundW ENDP
PUBLIC Proxy_SendDriverMessage
Proxy_SendDriverMessage PROC
    jmp qword ptr [g_winmm_procs + 80]
Proxy_SendDriverMessage ENDP
PUBLIC Proxy_WOWAppExit
Proxy_WOWAppExit PROC
    jmp qword ptr [g_winmm_procs + 88]
Proxy_WOWAppExit ENDP
PUBLIC Proxy_auxGetDevCapsA
Proxy_auxGetDevCapsA PROC
    jmp qword ptr [g_winmm_procs + 96]
Proxy_auxGetDevCapsA ENDP
PUBLIC Proxy_auxGetDevCapsW
Proxy_auxGetDevCapsW PROC
    jmp qword ptr [g_winmm_procs + 104]
Proxy_auxGetDevCapsW ENDP
PUBLIC Proxy_auxGetNumDevs
Proxy_auxGetNumDevs PROC
    jmp qword ptr [g_winmm_procs + 112]
Proxy_auxGetNumDevs ENDP
PUBLIC Proxy_auxGetVolume
Proxy_auxGetVolume PROC
    jmp qword ptr [g_winmm_procs + 120]
Proxy_auxGetVolume ENDP
PUBLIC Proxy_auxOutMessage
Proxy_auxOutMessage PROC
    jmp qword ptr [g_winmm_procs + 128]
Proxy_auxOutMessage ENDP
PUBLIC Proxy_auxSetVolume
Proxy_auxSetVolume PROC
    jmp qword ptr [g_winmm_procs + 136]
Proxy_auxSetVolume ENDP
PUBLIC Proxy_joyConfigChanged
Proxy_joyConfigChanged PROC
    jmp qword ptr [g_winmm_procs + 144]
Proxy_joyConfigChanged ENDP
PUBLIC Proxy_joyGetDevCapsA
Proxy_joyGetDevCapsA PROC
    jmp qword ptr [g_winmm_procs + 152]
Proxy_joyGetDevCapsA ENDP
PUBLIC Proxy_joyGetDevCapsW
Proxy_joyGetDevCapsW PROC
    jmp qword ptr [g_winmm_procs + 160]
Proxy_joyGetDevCapsW ENDP
PUBLIC Proxy_joyGetNumDevs
Proxy_joyGetNumDevs PROC
    jmp qword ptr [g_winmm_procs + 168]
Proxy_joyGetNumDevs ENDP
PUBLIC Proxy_joyGetPos
Proxy_joyGetPos PROC
    jmp qword ptr [g_winmm_procs + 176]
Proxy_joyGetPos ENDP
PUBLIC Proxy_joyGetPosEx
Proxy_joyGetPosEx PROC
    jmp qword ptr [g_winmm_procs + 184]
Proxy_joyGetPosEx ENDP
PUBLIC Proxy_joyGetThreshold
Proxy_joyGetThreshold PROC
    jmp qword ptr [g_winmm_procs + 192]
Proxy_joyGetThreshold ENDP
PUBLIC Proxy_joyReleaseCapture
Proxy_joyReleaseCapture PROC
    jmp qword ptr [g_winmm_procs + 200]
Proxy_joyReleaseCapture ENDP
PUBLIC Proxy_joySetCapture
Proxy_joySetCapture PROC
    jmp qword ptr [g_winmm_procs + 208]
Proxy_joySetCapture ENDP
PUBLIC Proxy_joySetThreshold
Proxy_joySetThreshold PROC
    jmp qword ptr [g_winmm_procs + 216]
Proxy_joySetThreshold ENDP
PUBLIC Proxy_mciDriverNotify
Proxy_mciDriverNotify PROC
    jmp qword ptr [g_winmm_procs + 224]
Proxy_mciDriverNotify ENDP
PUBLIC Proxy_mciDriverYield
Proxy_mciDriverYield PROC
    jmp qword ptr [g_winmm_procs + 232]
Proxy_mciDriverYield ENDP
PUBLIC Proxy_mciFreeCommandResource
Proxy_mciFreeCommandResource PROC
    jmp qword ptr [g_winmm_procs + 240]
Proxy_mciFreeCommandResource ENDP
PUBLIC Proxy_mciGetCreatorTask
Proxy_mciGetCreatorTask PROC
    jmp qword ptr [g_winmm_procs + 248]
Proxy_mciGetCreatorTask ENDP
PUBLIC Proxy_mciGetDeviceIDA
Proxy_mciGetDeviceIDA PROC
    jmp qword ptr [g_winmm_procs + 256]
Proxy_mciGetDeviceIDA ENDP
PUBLIC Proxy_mciGetDeviceIDFromElementIDA
Proxy_mciGetDeviceIDFromElementIDA PROC
    jmp qword ptr [g_winmm_procs + 264]
Proxy_mciGetDeviceIDFromElementIDA ENDP
PUBLIC Proxy_mciGetDeviceIDFromElementIDW
Proxy_mciGetDeviceIDFromElementIDW PROC
    jmp qword ptr [g_winmm_procs + 272]
Proxy_mciGetDeviceIDFromElementIDW ENDP
PUBLIC Proxy_mciGetDeviceIDW
Proxy_mciGetDeviceIDW PROC
    jmp qword ptr [g_winmm_procs + 280]
Proxy_mciGetDeviceIDW ENDP
PUBLIC Proxy_mciGetDriverData
Proxy_mciGetDriverData PROC
    jmp qword ptr [g_winmm_procs + 288]
Proxy_mciGetDriverData ENDP
PUBLIC Proxy_mciGetErrorStringA
Proxy_mciGetErrorStringA PROC
    jmp qword ptr [g_winmm_procs + 296]
Proxy_mciGetErrorStringA ENDP
PUBLIC Proxy_mciGetErrorStringW
Proxy_mciGetErrorStringW PROC
    jmp qword ptr [g_winmm_procs + 304]
Proxy_mciGetErrorStringW ENDP
PUBLIC Proxy_mciGetYieldProc
Proxy_mciGetYieldProc PROC
    jmp qword ptr [g_winmm_procs + 312]
Proxy_mciGetYieldProc ENDP
PUBLIC Proxy_mciLoadCommandResource
Proxy_mciLoadCommandResource PROC
    jmp qword ptr [g_winmm_procs + 320]
Proxy_mciLoadCommandResource ENDP
PUBLIC Proxy_mciSendCommandA
Proxy_mciSendCommandA PROC
    jmp qword ptr [g_winmm_procs + 328]
Proxy_mciSendCommandA ENDP
PUBLIC Proxy_mciSendCommandW
Proxy_mciSendCommandW PROC
    jmp qword ptr [g_winmm_procs + 336]
Proxy_mciSendCommandW ENDP
PUBLIC Proxy_mciSendStringA
Proxy_mciSendStringA PROC
    jmp qword ptr [g_winmm_procs + 344]
Proxy_mciSendStringA ENDP
PUBLIC Proxy_mciSendStringW
Proxy_mciSendStringW PROC
    jmp qword ptr [g_winmm_procs + 352]
Proxy_mciSendStringW ENDP
PUBLIC Proxy_mciSetDriverData
Proxy_mciSetDriverData PROC
    jmp qword ptr [g_winmm_procs + 360]
Proxy_mciSetDriverData ENDP
PUBLIC Proxy_mciSetYieldProc
Proxy_mciSetYieldProc PROC
    jmp qword ptr [g_winmm_procs + 368]
Proxy_mciSetYieldProc ENDP
PUBLIC Proxy_midiConnect
Proxy_midiConnect PROC
    jmp qword ptr [g_winmm_procs + 376]
Proxy_midiConnect ENDP
PUBLIC Proxy_midiDisconnect
Proxy_midiDisconnect PROC
    jmp qword ptr [g_winmm_procs + 384]
Proxy_midiDisconnect ENDP
PUBLIC Proxy_midiInAddBuffer
Proxy_midiInAddBuffer PROC
    jmp qword ptr [g_winmm_procs + 392]
Proxy_midiInAddBuffer ENDP
PUBLIC Proxy_midiInClose
Proxy_midiInClose PROC
    jmp qword ptr [g_winmm_procs + 400]
Proxy_midiInClose ENDP
PUBLIC Proxy_midiInGetDevCapsA
Proxy_midiInGetDevCapsA PROC
    jmp qword ptr [g_winmm_procs + 408]
Proxy_midiInGetDevCapsA ENDP
PUBLIC Proxy_midiInGetDevCapsW
Proxy_midiInGetDevCapsW PROC
    jmp qword ptr [g_winmm_procs + 416]
Proxy_midiInGetDevCapsW ENDP
PUBLIC Proxy_midiInGetErrorTextA
Proxy_midiInGetErrorTextA PROC
    jmp qword ptr [g_winmm_procs + 424]
Proxy_midiInGetErrorTextA ENDP
PUBLIC Proxy_midiInGetErrorTextW
Proxy_midiInGetErrorTextW PROC
    jmp qword ptr [g_winmm_procs + 432]
Proxy_midiInGetErrorTextW ENDP
PUBLIC Proxy_midiInGetID
Proxy_midiInGetID PROC
    jmp qword ptr [g_winmm_procs + 440]
Proxy_midiInGetID ENDP
PUBLIC Proxy_midiInGetNumDevs
Proxy_midiInGetNumDevs PROC
    jmp qword ptr [g_winmm_procs + 448]
Proxy_midiInGetNumDevs ENDP
PUBLIC Proxy_midiInMessage
Proxy_midiInMessage PROC
    jmp qword ptr [g_winmm_procs + 456]
Proxy_midiInMessage ENDP
PUBLIC Proxy_midiInOpen
Proxy_midiInOpen PROC
    jmp qword ptr [g_winmm_procs + 464]
Proxy_midiInOpen ENDP
PUBLIC Proxy_midiInPrepareHeader
Proxy_midiInPrepareHeader PROC
    jmp qword ptr [g_winmm_procs + 472]
Proxy_midiInPrepareHeader ENDP
PUBLIC Proxy_midiInReset
Proxy_midiInReset PROC
    jmp qword ptr [g_winmm_procs + 480]
Proxy_midiInReset ENDP
PUBLIC Proxy_midiInStart
Proxy_midiInStart PROC
    jmp qword ptr [g_winmm_procs + 488]
Proxy_midiInStart ENDP
PUBLIC Proxy_midiInStop
Proxy_midiInStop PROC
    jmp qword ptr [g_winmm_procs + 496]
Proxy_midiInStop ENDP
PUBLIC Proxy_midiInUnprepareHeader
Proxy_midiInUnprepareHeader PROC
    jmp qword ptr [g_winmm_procs + 504]
Proxy_midiInUnprepareHeader ENDP
PUBLIC Proxy_midiOutCacheDrumPatches
Proxy_midiOutCacheDrumPatches PROC
    jmp qword ptr [g_winmm_procs + 512]
Proxy_midiOutCacheDrumPatches ENDP
PUBLIC Proxy_midiOutCachePatches
Proxy_midiOutCachePatches PROC
    jmp qword ptr [g_winmm_procs + 520]
Proxy_midiOutCachePatches ENDP
PUBLIC Proxy_midiOutClose
Proxy_midiOutClose PROC
    jmp qword ptr [g_winmm_procs + 528]
Proxy_midiOutClose ENDP
PUBLIC Proxy_midiOutGetDevCapsA
Proxy_midiOutGetDevCapsA PROC
    jmp qword ptr [g_winmm_procs + 536]
Proxy_midiOutGetDevCapsA ENDP
PUBLIC Proxy_midiOutGetDevCapsW
Proxy_midiOutGetDevCapsW PROC
    jmp qword ptr [g_winmm_procs + 544]
Proxy_midiOutGetDevCapsW ENDP
PUBLIC Proxy_midiOutGetErrorTextA
Proxy_midiOutGetErrorTextA PROC
    jmp qword ptr [g_winmm_procs + 552]
Proxy_midiOutGetErrorTextA ENDP
PUBLIC Proxy_midiOutGetErrorTextW
Proxy_midiOutGetErrorTextW PROC
    jmp qword ptr [g_winmm_procs + 560]
Proxy_midiOutGetErrorTextW ENDP
PUBLIC Proxy_midiOutGetID
Proxy_midiOutGetID PROC
    jmp qword ptr [g_winmm_procs + 568]
Proxy_midiOutGetID ENDP
PUBLIC Proxy_midiOutGetNumDevs
Proxy_midiOutGetNumDevs PROC
    jmp qword ptr [g_winmm_procs + 576]
Proxy_midiOutGetNumDevs ENDP
PUBLIC Proxy_midiOutGetVolume
Proxy_midiOutGetVolume PROC
    jmp qword ptr [g_winmm_procs + 584]
Proxy_midiOutGetVolume ENDP
PUBLIC Proxy_midiOutLongMsg
Proxy_midiOutLongMsg PROC
    jmp qword ptr [g_winmm_procs + 592]
Proxy_midiOutLongMsg ENDP
PUBLIC Proxy_midiOutMessage
Proxy_midiOutMessage PROC
    jmp qword ptr [g_winmm_procs + 600]
Proxy_midiOutMessage ENDP
PUBLIC Proxy_midiOutOpen
Proxy_midiOutOpen PROC
    jmp qword ptr [g_winmm_procs + 608]
Proxy_midiOutOpen ENDP
PUBLIC Proxy_midiOutPrepareHeader
Proxy_midiOutPrepareHeader PROC
    jmp qword ptr [g_winmm_procs + 616]
Proxy_midiOutPrepareHeader ENDP
PUBLIC Proxy_midiOutReset
Proxy_midiOutReset PROC
    jmp qword ptr [g_winmm_procs + 624]
Proxy_midiOutReset ENDP
PUBLIC Proxy_midiOutSetVolume
Proxy_midiOutSetVolume PROC
    jmp qword ptr [g_winmm_procs + 632]
Proxy_midiOutSetVolume ENDP
PUBLIC Proxy_midiOutShortMsg
Proxy_midiOutShortMsg PROC
    jmp qword ptr [g_winmm_procs + 640]
Proxy_midiOutShortMsg ENDP
PUBLIC Proxy_midiOutUnprepareHeader
Proxy_midiOutUnprepareHeader PROC
    jmp qword ptr [g_winmm_procs + 648]
Proxy_midiOutUnprepareHeader ENDP
PUBLIC Proxy_midiStreamClose
Proxy_midiStreamClose PROC
    jmp qword ptr [g_winmm_procs + 656]
Proxy_midiStreamClose ENDP
PUBLIC Proxy_midiStreamOpen
Proxy_midiStreamOpen PROC
    jmp qword ptr [g_winmm_procs + 664]
Proxy_midiStreamOpen ENDP
PUBLIC Proxy_midiStreamOut
Proxy_midiStreamOut PROC
    jmp qword ptr [g_winmm_procs + 672]
Proxy_midiStreamOut ENDP
PUBLIC Proxy_midiStreamPause
Proxy_midiStreamPause PROC
    jmp qword ptr [g_winmm_procs + 680]
Proxy_midiStreamPause ENDP
PUBLIC Proxy_midiStreamPosition
Proxy_midiStreamPosition PROC
    jmp qword ptr [g_winmm_procs + 688]
Proxy_midiStreamPosition ENDP
PUBLIC Proxy_midiStreamProperty
Proxy_midiStreamProperty PROC
    jmp qword ptr [g_winmm_procs + 696]
Proxy_midiStreamProperty ENDP
PUBLIC Proxy_midiStreamRestart
Proxy_midiStreamRestart PROC
    jmp qword ptr [g_winmm_procs + 704]
Proxy_midiStreamRestart ENDP
PUBLIC Proxy_midiStreamStop
Proxy_midiStreamStop PROC
    jmp qword ptr [g_winmm_procs + 712]
Proxy_midiStreamStop ENDP
PUBLIC Proxy_mixerClose
Proxy_mixerClose PROC
    jmp qword ptr [g_winmm_procs + 720]
Proxy_mixerClose ENDP
PUBLIC Proxy_mixerGetControlDetailsA
Proxy_mixerGetControlDetailsA PROC
    jmp qword ptr [g_winmm_procs + 728]
Proxy_mixerGetControlDetailsA ENDP
PUBLIC Proxy_mixerGetControlDetailsW
Proxy_mixerGetControlDetailsW PROC
    jmp qword ptr [g_winmm_procs + 736]
Proxy_mixerGetControlDetailsW ENDP
PUBLIC Proxy_mixerGetDevCapsA
Proxy_mixerGetDevCapsA PROC
    jmp qword ptr [g_winmm_procs + 744]
Proxy_mixerGetDevCapsA ENDP
PUBLIC Proxy_mixerGetDevCapsW
Proxy_mixerGetDevCapsW PROC
    jmp qword ptr [g_winmm_procs + 752]
Proxy_mixerGetDevCapsW ENDP
PUBLIC Proxy_mixerGetID
Proxy_mixerGetID PROC
    jmp qword ptr [g_winmm_procs + 760]
Proxy_mixerGetID ENDP
PUBLIC Proxy_mixerGetLineControlsA
Proxy_mixerGetLineControlsA PROC
    jmp qword ptr [g_winmm_procs + 768]
Proxy_mixerGetLineControlsA ENDP
PUBLIC Proxy_mixerGetLineControlsW
Proxy_mixerGetLineControlsW PROC
    jmp qword ptr [g_winmm_procs + 776]
Proxy_mixerGetLineControlsW ENDP
PUBLIC Proxy_mixerGetLineInfoA
Proxy_mixerGetLineInfoA PROC
    jmp qword ptr [g_winmm_procs + 784]
Proxy_mixerGetLineInfoA ENDP
PUBLIC Proxy_mixerGetLineInfoW
Proxy_mixerGetLineInfoW PROC
    jmp qword ptr [g_winmm_procs + 792]
Proxy_mixerGetLineInfoW ENDP
PUBLIC Proxy_mixerGetNumDevs
Proxy_mixerGetNumDevs PROC
    jmp qword ptr [g_winmm_procs + 800]
Proxy_mixerGetNumDevs ENDP
PUBLIC Proxy_mixerMessage
Proxy_mixerMessage PROC
    jmp qword ptr [g_winmm_procs + 808]
Proxy_mixerMessage ENDP
PUBLIC Proxy_mixerOpen
Proxy_mixerOpen PROC
    jmp qword ptr [g_winmm_procs + 816]
Proxy_mixerOpen ENDP
PUBLIC Proxy_mixerSetControlDetails
Proxy_mixerSetControlDetails PROC
    jmp qword ptr [g_winmm_procs + 824]
Proxy_mixerSetControlDetails ENDP
PUBLIC Proxy_mmDrvInstall
Proxy_mmDrvInstall PROC
    jmp qword ptr [g_winmm_procs + 832]
Proxy_mmDrvInstall ENDP
PUBLIC Proxy_mmGetCurrentTask
Proxy_mmGetCurrentTask PROC
    jmp qword ptr [g_winmm_procs + 840]
Proxy_mmGetCurrentTask ENDP
PUBLIC Proxy_mmTaskBlock
Proxy_mmTaskBlock PROC
    jmp qword ptr [g_winmm_procs + 848]
Proxy_mmTaskBlock ENDP
PUBLIC Proxy_mmTaskCreate
Proxy_mmTaskCreate PROC
    jmp qword ptr [g_winmm_procs + 856]
Proxy_mmTaskCreate ENDP
PUBLIC Proxy_mmTaskSignal
Proxy_mmTaskSignal PROC
    jmp qword ptr [g_winmm_procs + 864]
Proxy_mmTaskSignal ENDP
PUBLIC Proxy_mmTaskYield
Proxy_mmTaskYield PROC
    jmp qword ptr [g_winmm_procs + 872]
Proxy_mmTaskYield ENDP
PUBLIC Proxy_mmioAdvance
Proxy_mmioAdvance PROC
    jmp qword ptr [g_winmm_procs + 880]
Proxy_mmioAdvance ENDP
PUBLIC Proxy_mmioAscend
Proxy_mmioAscend PROC
    jmp qword ptr [g_winmm_procs + 888]
Proxy_mmioAscend ENDP
PUBLIC Proxy_mmioClose
Proxy_mmioClose PROC
    jmp qword ptr [g_winmm_procs + 896]
Proxy_mmioClose ENDP
PUBLIC Proxy_mmioCreateChunk
Proxy_mmioCreateChunk PROC
    jmp qword ptr [g_winmm_procs + 904]
Proxy_mmioCreateChunk ENDP
PUBLIC Proxy_mmioDescend
Proxy_mmioDescend PROC
    jmp qword ptr [g_winmm_procs + 912]
Proxy_mmioDescend ENDP
PUBLIC Proxy_mmioFlush
Proxy_mmioFlush PROC
    jmp qword ptr [g_winmm_procs + 920]
Proxy_mmioFlush ENDP
PUBLIC Proxy_mmioGetInfo
Proxy_mmioGetInfo PROC
    jmp qword ptr [g_winmm_procs + 928]
Proxy_mmioGetInfo ENDP
PUBLIC Proxy_mmioInstallIOProcA
Proxy_mmioInstallIOProcA PROC
    jmp qword ptr [g_winmm_procs + 936]
Proxy_mmioInstallIOProcA ENDP
PUBLIC Proxy_mmioInstallIOProcW
Proxy_mmioInstallIOProcW PROC
    jmp qword ptr [g_winmm_procs + 944]
Proxy_mmioInstallIOProcW ENDP
PUBLIC Proxy_mmioOpenA
Proxy_mmioOpenA PROC
    jmp qword ptr [g_winmm_procs + 952]
Proxy_mmioOpenA ENDP
PUBLIC Proxy_mmioOpenW
Proxy_mmioOpenW PROC
    jmp qword ptr [g_winmm_procs + 960]
Proxy_mmioOpenW ENDP
PUBLIC Proxy_mmioRead
Proxy_mmioRead PROC
    jmp qword ptr [g_winmm_procs + 968]
Proxy_mmioRead ENDP
PUBLIC Proxy_mmioRenameA
Proxy_mmioRenameA PROC
    jmp qword ptr [g_winmm_procs + 976]
Proxy_mmioRenameA ENDP
PUBLIC Proxy_mmioRenameW
Proxy_mmioRenameW PROC
    jmp qword ptr [g_winmm_procs + 984]
Proxy_mmioRenameW ENDP
PUBLIC Proxy_mmioSeek
Proxy_mmioSeek PROC
    jmp qword ptr [g_winmm_procs + 992]
Proxy_mmioSeek ENDP
PUBLIC Proxy_mmioSendMessage
Proxy_mmioSendMessage PROC
    jmp qword ptr [g_winmm_procs + 1000]
Proxy_mmioSendMessage ENDP
PUBLIC Proxy_mmioSetBuffer
Proxy_mmioSetBuffer PROC
    jmp qword ptr [g_winmm_procs + 1008]
Proxy_mmioSetBuffer ENDP
PUBLIC Proxy_mmioSetInfo
Proxy_mmioSetInfo PROC
    jmp qword ptr [g_winmm_procs + 1016]
Proxy_mmioSetInfo ENDP
PUBLIC Proxy_mmioStringToFOURCCA
Proxy_mmioStringToFOURCCA PROC
    jmp qword ptr [g_winmm_procs + 1024]
Proxy_mmioStringToFOURCCA ENDP
PUBLIC Proxy_mmioStringToFOURCCW
Proxy_mmioStringToFOURCCW PROC
    jmp qword ptr [g_winmm_procs + 1032]
Proxy_mmioStringToFOURCCW ENDP
PUBLIC Proxy_mmioWrite
Proxy_mmioWrite PROC
    jmp qword ptr [g_winmm_procs + 1040]
Proxy_mmioWrite ENDP
PUBLIC Proxy_mmsystemGetVersion
Proxy_mmsystemGetVersion PROC
    jmp qword ptr [g_winmm_procs + 1048]
Proxy_mmsystemGetVersion ENDP
PUBLIC Proxy_sndPlaySoundA
Proxy_sndPlaySoundA PROC
    jmp qword ptr [g_winmm_procs + 1056]
Proxy_sndPlaySoundA ENDP
PUBLIC Proxy_sndPlaySoundW
Proxy_sndPlaySoundW PROC
    jmp qword ptr [g_winmm_procs + 1064]
Proxy_sndPlaySoundW ENDP
PUBLIC Proxy_timeBeginPeriod
Proxy_timeBeginPeriod PROC
    jmp qword ptr [g_winmm_procs + 1072]
Proxy_timeBeginPeriod ENDP
PUBLIC Proxy_timeEndPeriod
Proxy_timeEndPeriod PROC
    jmp qword ptr [g_winmm_procs + 1080]
Proxy_timeEndPeriod ENDP
PUBLIC Proxy_timeGetDevCaps
Proxy_timeGetDevCaps PROC
    jmp qword ptr [g_winmm_procs + 1088]
Proxy_timeGetDevCaps ENDP
PUBLIC Proxy_timeGetSystemTime
Proxy_timeGetSystemTime PROC
    jmp qword ptr [g_winmm_procs + 1096]
Proxy_timeGetSystemTime ENDP
PUBLIC Proxy_timeGetTime
Proxy_timeGetTime PROC
    jmp qword ptr [g_winmm_procs + 1104]
Proxy_timeGetTime ENDP
PUBLIC Proxy_timeKillEvent
Proxy_timeKillEvent PROC
    jmp qword ptr [g_winmm_procs + 1112]
Proxy_timeKillEvent ENDP
PUBLIC Proxy_timeSetEvent
Proxy_timeSetEvent PROC
    jmp qword ptr [g_winmm_procs + 1120]
Proxy_timeSetEvent ENDP
PUBLIC Proxy_waveInAddBuffer
Proxy_waveInAddBuffer PROC
    jmp qword ptr [g_winmm_procs + 1128]
Proxy_waveInAddBuffer ENDP
PUBLIC Proxy_waveInClose
Proxy_waveInClose PROC
    jmp qword ptr [g_winmm_procs + 1136]
Proxy_waveInClose ENDP
PUBLIC Proxy_waveInGetDevCapsA
Proxy_waveInGetDevCapsA PROC
    jmp qword ptr [g_winmm_procs + 1144]
Proxy_waveInGetDevCapsA ENDP
PUBLIC Proxy_waveInGetDevCapsW
Proxy_waveInGetDevCapsW PROC
    jmp qword ptr [g_winmm_procs + 1152]
Proxy_waveInGetDevCapsW ENDP
PUBLIC Proxy_waveInGetErrorTextA
Proxy_waveInGetErrorTextA PROC
    jmp qword ptr [g_winmm_procs + 1160]
Proxy_waveInGetErrorTextA ENDP
PUBLIC Proxy_waveInGetErrorTextW
Proxy_waveInGetErrorTextW PROC
    jmp qword ptr [g_winmm_procs + 1168]
Proxy_waveInGetErrorTextW ENDP
PUBLIC Proxy_waveInGetID
Proxy_waveInGetID PROC
    jmp qword ptr [g_winmm_procs + 1176]
Proxy_waveInGetID ENDP
PUBLIC Proxy_waveInGetNumDevs
Proxy_waveInGetNumDevs PROC
    jmp qword ptr [g_winmm_procs + 1184]
Proxy_waveInGetNumDevs ENDP
PUBLIC Proxy_waveInGetPosition
Proxy_waveInGetPosition PROC
    jmp qword ptr [g_winmm_procs + 1192]
Proxy_waveInGetPosition ENDP
PUBLIC Proxy_waveInMessage
Proxy_waveInMessage PROC
    jmp qword ptr [g_winmm_procs + 1200]
Proxy_waveInMessage ENDP
PUBLIC Proxy_waveInOpen
Proxy_waveInOpen PROC
    jmp qword ptr [g_winmm_procs + 1208]
Proxy_waveInOpen ENDP
PUBLIC Proxy_waveInPrepareHeader
Proxy_waveInPrepareHeader PROC
    jmp qword ptr [g_winmm_procs + 1216]
Proxy_waveInPrepareHeader ENDP
PUBLIC Proxy_waveInReset
Proxy_waveInReset PROC
    jmp qword ptr [g_winmm_procs + 1224]
Proxy_waveInReset ENDP
PUBLIC Proxy_waveInStart
Proxy_waveInStart PROC
    jmp qword ptr [g_winmm_procs + 1232]
Proxy_waveInStart ENDP
PUBLIC Proxy_waveInStop
Proxy_waveInStop PROC
    jmp qword ptr [g_winmm_procs + 1240]
Proxy_waveInStop ENDP
PUBLIC Proxy_waveInUnprepareHeader
Proxy_waveInUnprepareHeader PROC
    jmp qword ptr [g_winmm_procs + 1248]
Proxy_waveInUnprepareHeader ENDP
PUBLIC Proxy_waveOutBreakLoop
Proxy_waveOutBreakLoop PROC
    jmp qword ptr [g_winmm_procs + 1256]
Proxy_waveOutBreakLoop ENDP
PUBLIC Proxy_waveOutClose
Proxy_waveOutClose PROC
    jmp qword ptr [g_winmm_procs + 1264]
Proxy_waveOutClose ENDP
PUBLIC Proxy_waveOutGetDevCapsA
Proxy_waveOutGetDevCapsA PROC
    jmp qword ptr [g_winmm_procs + 1272]
Proxy_waveOutGetDevCapsA ENDP
PUBLIC Proxy_waveOutGetDevCapsW
Proxy_waveOutGetDevCapsW PROC
    jmp qword ptr [g_winmm_procs + 1280]
Proxy_waveOutGetDevCapsW ENDP
PUBLIC Proxy_waveOutGetErrorTextA
Proxy_waveOutGetErrorTextA PROC
    jmp qword ptr [g_winmm_procs + 1288]
Proxy_waveOutGetErrorTextA ENDP
PUBLIC Proxy_waveOutGetErrorTextW
Proxy_waveOutGetErrorTextW PROC
    jmp qword ptr [g_winmm_procs + 1296]
Proxy_waveOutGetErrorTextW ENDP
PUBLIC Proxy_waveOutGetID
Proxy_waveOutGetID PROC
    jmp qword ptr [g_winmm_procs + 1304]
Proxy_waveOutGetID ENDP
PUBLIC Proxy_waveOutGetNumDevs
Proxy_waveOutGetNumDevs PROC
    jmp qword ptr [g_winmm_procs + 1312]
Proxy_waveOutGetNumDevs ENDP
PUBLIC Proxy_waveOutGetPitch
Proxy_waveOutGetPitch PROC
    jmp qword ptr [g_winmm_procs + 1320]
Proxy_waveOutGetPitch ENDP
PUBLIC Proxy_waveOutGetPlaybackRate
Proxy_waveOutGetPlaybackRate PROC
    jmp qword ptr [g_winmm_procs + 1328]
Proxy_waveOutGetPlaybackRate ENDP
PUBLIC Proxy_waveOutGetPosition
Proxy_waveOutGetPosition PROC
    jmp qword ptr [g_winmm_procs + 1336]
Proxy_waveOutGetPosition ENDP
PUBLIC Proxy_waveOutGetVolume
Proxy_waveOutGetVolume PROC
    jmp qword ptr [g_winmm_procs + 1344]
Proxy_waveOutGetVolume ENDP
PUBLIC Proxy_waveOutMessage
Proxy_waveOutMessage PROC
    jmp qword ptr [g_winmm_procs + 1352]
Proxy_waveOutMessage ENDP
PUBLIC Proxy_waveOutOpen
Proxy_waveOutOpen PROC
    jmp qword ptr [g_winmm_procs + 1360]
Proxy_waveOutOpen ENDP
PUBLIC Proxy_waveOutPause
Proxy_waveOutPause PROC
    jmp qword ptr [g_winmm_procs + 1368]
Proxy_waveOutPause ENDP
PUBLIC Proxy_waveOutPrepareHeader
Proxy_waveOutPrepareHeader PROC
    jmp qword ptr [g_winmm_procs + 1376]
Proxy_waveOutPrepareHeader ENDP
PUBLIC Proxy_waveOutReset
Proxy_waveOutReset PROC
    jmp qword ptr [g_winmm_procs + 1384]
Proxy_waveOutReset ENDP
PUBLIC Proxy_waveOutRestart
Proxy_waveOutRestart PROC
    jmp qword ptr [g_winmm_procs + 1392]
Proxy_waveOutRestart ENDP
PUBLIC Proxy_waveOutSetPitch
Proxy_waveOutSetPitch PROC
    jmp qword ptr [g_winmm_procs + 1400]
Proxy_waveOutSetPitch ENDP
PUBLIC Proxy_waveOutSetPlaybackRate
Proxy_waveOutSetPlaybackRate PROC
    jmp qword ptr [g_winmm_procs + 1408]
Proxy_waveOutSetPlaybackRate ENDP
PUBLIC Proxy_waveOutSetVolume
Proxy_waveOutSetVolume PROC
    jmp qword ptr [g_winmm_procs + 1416]
Proxy_waveOutSetVolume ENDP
PUBLIC Proxy_waveOutUnprepareHeader
Proxy_waveOutUnprepareHeader PROC
    jmp qword ptr [g_winmm_procs + 1424]
Proxy_waveOutUnprepareHeader ENDP
PUBLIC Proxy_waveOutWrite
Proxy_waveOutWrite PROC
    jmp qword ptr [g_winmm_procs + 1432]
Proxy_waveOutWrite ENDP
END
