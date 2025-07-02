/*
 * Copyright 2020-2023 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

// This test is exercising the NXP Voice UI solution: Voice Intelligent Technology.
// VIT is supporting wakeword detection and voice commands recognition features.
// Custom Wakeword and Voice commands can be defined with the VIT Model
// Generation online tool : vit.nxp.com
// More information on VIT technology can be found on the VIT web site :
// https://www.nxp.com/design/software/embedded-software/voice-intelligent-technology:VOICE-INTELLIGENT-TECHNOLOGY


#include "VIT_helper.h"
#include "VIT_action_executor.h"

#if !defined(VIT_MODEL_FILE_BIN)
#include "VIT_Model_en.h"
#include "VIT_Model_cn.h"
#if !defined(SPEECH_TO_INTENT)
#include "VIT_Model_cn.h"
#include "VIT_Model_tr.h"
#include "VIT_Model_de.h"
#include "VIT_Model_es.h"
#include "VIT_Model_ja.h"
#include "VIT_Model_ko.h"
#include "VIT_Model_fr.h"
#include "VIT_Model_it.h"
#include "VIT_Model_pt.h"
#endif // SPEECH_TO_INTENT
#else
// VIT_Model will read from binary file 
PL_UINT8* VIT_Model_en = PL_NULL;
PL_UINT8* VIT_Model_cn = PL_NULL;
#if !defined(SPEECH_TO_INTENT)
PL_UINT8* VIT_Model_de = PL_NULL;
PL_UINT8* VIT_Model_es = PL_NULL;
PL_UINT8* VIT_Model_ja = PL_NULL;
PL_UINT8* VIT_Model_tr = PL_NULL;
PL_UINT8* VIT_Model_ko = PL_NULL;
PL_UINT8* VIT_Model_pt = PL_NULL;
PL_UINT8* VIT_Model_fr = PL_NULL;
PL_UINT8* VIT_Model_it = PL_NULL;
#endif // SPEECH_TO_INTENT
#endif // VIT_MODEL_FILE_BIN

#include <stdio.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <asm/unistd.h>
#include <assert.h>
#include <getopt.h>
#include <unistd.h>
#include <sys/syscall.h>

#include <alsa/asoundlib.h>

#if defined  VERSION_CTRL
__attribute__((unused)) static char const ident_core_functions[] = "$Id: core_functions "CORE_FUNCTIONS_VER" $";
__attribute__((unused)) static char const ident_makefiles[] = "$Id: makefiles "MAKEFILES_VER" $";
__attribute__((unused)) static char const ident_vce[] = "$Id: vce "VCE_VER" $";
__attribute__((unused)) static char const ident_vit[] = "$Id: vit "VIT_VER" $";
__attribute__((unused)) static char const ident_vit_tests[] = "$Id: vit_tests "VIT_TESTS_VER" $";
#endif

#define RECOVER_RETRY_COUNT 5
#define DEFAULT_OUT_NAME "out.pcm"
#define VIT_MODEL_FILE_BIN_PATH   "../"

int g_verbose = 0;
int g_time = 60; // one minute
int g_iterations;

extern snd_pcm_t *g_capture_handle;
extern snd_pcm_format_t g_format;
extern int g_buffer_frames;

#if defined(ARCH_AARCH64)
typedef struct {
  const char *name;
} imx_names_t;

static imx_names_t imx_names[] = {
  [VIT_IMX8MA53] = {"IMX8MA53"},
  [VIT_IMX8ULPA35] = {"IMX8ULPA35"},
  [VIT_IMX9XA55] = {"IMX9XA55"},
};
#endif

static void display_usage() {
  LOG("vit-imx\n");
  LOG( "--device, -d: alsa_device, alsa device\n");
#if defined(ARCH_AARCH64)
  LOG( "--imx_device, -i: i.MX device: \n\t");
  for(int i = 0; i < VIT_NB_OF_DEVICES + 1; i++)
  {
    if (imx_names[i].name != NULL)
    {
      LOG("%s, ", imx_names[i].name);
    }
  }
  LOG( "\n");
#endif
  LOG( "--language, -l: language, ENGLISH, MANDARIN\n");
  LOG( "--show_commands, -s: language, ENGLISH, MANDARIN show available commands\n");
  LOG( "--verbose, -v: [0|1]: verbose\n");
  LOG( "--time, -t: [int]: detection duration in sec\n");
  LOG( "--record, -r: record to file\n");
  LOG( "--out, -o: [string]: output filename, default: %s\n", DEFAULT_OUT_NAME);
  LOG( "\n");
}

// Configure the detection period in second for each command
// VIT will return UNKNOWN if no command is recognized during this time span.
#if defined(SPEECH_TO_INTENT)
#if defined(SIE_SINGLE)
#define VIT_COMMAND_TIME_SPAN 5.0 // in second
#elif defined(SIE_MULTI)
#define VIT_COMMAND_TIME_SPAN 8.0 // in second
#else
#define VIT_COMMAND_TIME_SPAN 5.0 // in second
#endif
#else  // Voice Commands case
#define VIT_COMMAND_TIME_SPAN 3.0 // in second
#endif

/*!
 * @brief Main function
 */
int main(int argc, char *argv[])
{
  char *alsa_device = NULL;
  char *language = NULL;
  char *out_name = NULL;
  int show_commands = 0;
#if defined(ARCH_AARCH64)
  char *imx_device = NULL;
  int device_id = VIT_IMX8MA53;
#else
  int device_id = -1;
#endif

  g_iterations = g_time * VIT_SAMPLE_RATE / g_buffer_frames;
  int c;
  int retry = RECOVER_RETRY_COUNT;
  const int silent = 0;
  bool record = false;
  int fd = 0;
  int buffer_size = 0;

  while (1) {
    static struct option long_options[] = {
      {"device", required_argument, NULL, 'd'},
      {"language", required_argument, NULL, 'l'},
      {"verbose", required_argument, NULL, 'v'},
      {"show_commands", required_argument, NULL, 's'},
      {"time", required_argument, NULL, 't'},
      {"record", no_argument, NULL, 'r'},
      {"out", required_argument, NULL, 'o'},
#if defined(ARCH_AARCH64)
      {"imx_device", optional_argument, NULL, 'i'},
#endif
      {NULL, 0, NULL, 0}};

    /* getopt_long stores the option index here. */
    int option_index = 0;

#if defined(ARCH_AARCH64)
    const char *optstring = "d:o:l:v:s:t:i:r";
#else
    const char *optstring = "d:o:l:v:s:t:r";
#endif
    c = getopt_long(argc, argv,
                    optstring, long_options,
                    &option_index);

    /* Detect the end of the options. */
    if (c == -1) break;

    switch (c) {
      case 'd':
        alsa_device = optarg;
        break;
      case 'l':
        language = optarg;
        break;
      case 'v':
        g_verbose = strtol(optarg, NULL, 10);
        break;
      case 's':
        language = optarg;
        show_commands = 1;
        break;
      case 't':
        g_time = strtol(optarg, NULL, 10);
        g_iterations = g_time * VIT_SAMPLE_RATE / g_buffer_frames;
        break;
      case 'r':
        record = true;
        break;
      case 'o':
        out_name = optarg;
        break;
#if defined(ARCH_AARCH64)
      case 'i':
        imx_device = optarg;
        break;
#endif
      case 'h':
      case '?':
        display_usage();
        exit(-1);
      default:
        exit(-1);
    }
  }

  if (argc < 3) {
    display_usage();
    exit(-1);
  }

#if defined(ARCH_AARCH64)
  if (imx_device != NULL) {
    int i;
    for(i = 0; i < VIT_NB_OF_DEVICES + 1; i++)
    {
      if (imx_names[i].name && strncmp(imx_device, imx_names[i].name, strlen(imx_names[i].name)) == 0)
      {
        device_id = i;
        break;
      }
    }
    if (i > VIT_NB_OF_DEVICES)
    {
      ERROR("\nWrong i.MX device! (%d)\n", i);
      display_usage();
      return -1;
    }
  } else {
      LOG("\ni.MX device (--i) not specified, defaulting to %s\n\n", imx_names[device_id].name);
  }
#endif

  if ((show_commands == 0) && (set_up_alsa(alsa_device) != 0)) {
    ERROR("Alsa setup failed\n");
    return -1;
  }

#ifdef PERF_MEASURE
  int perf_fd = set_up_perf();
#endif

  char *buffer;
  int err;

  PL_MemoryTable_st       memorytable;
  PL_INT16                *inputbuffer;
  VIT_Handle_t            handle = PL_NULL;
  VIT_ControlParams_st    controlparams;
  VIT_ReturnStatus_en     status = 0;
  VIT_VoiceCommand_st     voiceCommand;
  VIT_WakeWord_st         wakeWord;
  VIT_Intent_st           Intent;
  
  // used for model in binary format
  PL_UINT8* VIT_Model_Bin_Ori = NULL;
  char VIT_Model_Binary_File_Name[1024]= "";

  VIT_InstanceParams_st   instparams = {
    .SampleRate_Hz   = VIT_SAMPLE_RATE,
    .SamplesPerFrame = g_buffer_frames,
    .NumberOfChannel = _1CHAN,
    .APIVersion      = VIT_API_VERSION,
    .DeviceId        = device_id
  };
  const PL_UINT8          *VIT_Model = NULL;
  size_t                  VIT_Model_Size = 0;
  VIT_DetectionStatus_en  VIT_DetectionResults = VIT_NO_DETECTION;

  if (language != NULL) {
    if (strcasecmp(language, "ENGLISH") == 0)
    {

      VIT_Model = VIT_Model_en;
      VIT_Model_Size = sizeof(VIT_Model_en);
      strcpy(VIT_Model_Binary_File_Name, VIT_MODEL_FILE_BIN_PATH"VIT_Model_en.bin");
    }
    else if (strcasecmp(language, "MANDARIN") == 0)
    {
      VIT_Model = VIT_Model_cn;
      VIT_Model_Size = sizeof(VIT_Model_cn);
      strcpy(VIT_Model_Binary_File_Name, VIT_MODEL_FILE_BIN_PATH"VIT_Model_cn.bin");
    }
#ifndef SPEECH_TO_INTENT
    else if (strcasecmp(language, "TURKISH") == 0)
    {
      VIT_Model = VIT_Model_tr;
      VIT_Model_Size = sizeof(VIT_Model_tr);
      strcpy(VIT_Model_Binary_File_Name, VIT_MODEL_FILE_BIN_PATH"VIT_Model_tr.bin");
    }
    else if (strcasecmp(language, "GERMAN") == 0)
    {
      VIT_Model = VIT_Model_de;
      VIT_Model_Size = sizeof(VIT_Model_de);
      strcpy(VIT_Model_Binary_File_Name, VIT_MODEL_FILE_BIN_PATH"VIT_Model_de.bin");
    }
    else if (strcasecmp(language, "SPANISH") == 0)
    {
      VIT_Model = VIT_Model_es;
      VIT_Model_Size = sizeof(VIT_Model_es);
      strcpy(VIT_Model_Binary_File_Name, VIT_MODEL_FILE_BIN_PATH"VIT_Model_es.bin");
    }
    else if (strcasecmp(language, "JAPANESE") == 0)
    {
      VIT_Model = VIT_Model_ja;
      VIT_Model_Size = sizeof(VIT_Model_ja);
      strcpy(VIT_Model_Binary_File_Name, VIT_MODEL_FILE_BIN_PATH"VIT_Model_ja.bin");
    }
    else if (strcasecmp(language, "KOREAN") == 0)
    {
      VIT_Model = VIT_Model_ko;
      VIT_Model_Size = sizeof(VIT_Model_ko);
      strcpy(VIT_Model_Binary_File_Name, VIT_MODEL_FILE_BIN_PATH"VIT_Model_ko.bin");
    }
    else if (strcasecmp(language, "FRENCH") == 0)
    {
      VIT_Model = VIT_Model_fr;
      VIT_Model_Size = sizeof(VIT_Model_fr);
      strcpy(VIT_Model_Binary_File_Name, VIT_MODEL_FILE_BIN_PATH"VIT_Model_fr.bin");
    }
    else if (strcasecmp(language, "ITALIAN") == 0)
    {
      VIT_Model = VIT_Model_it;
      VIT_Model_Size = sizeof(VIT_Model_it);
      strcpy(VIT_Model_Binary_File_Name, VIT_MODEL_FILE_BIN_PATH"VIT_Model_it.bin");
    }
    else if (strcasecmp(language, "PORTUGUESE") == 0)
    {
      VIT_Model = VIT_Model_pt;
      VIT_Model_Size = sizeof(VIT_Model_pt);
      strcpy(VIT_Model_Binary_File_Name, VIT_MODEL_FILE_BIN_PATH"VIT_Model_pt.bin");
    }
#endif // ACOUSTIC_MODEL_TF
    else {
      ERROR("Language '%s' not supported\n", language);
      return -1;
    }
  }
  
#if defined(VIT_MODEL_FILE_BIN)
    FILE *VIT_Model_File_Bin;
    PL_UINT8* VIT_Model_Bin = NULL;

    //allocate Internal buffer to store Model binary
    //take care of the Byte alignment
#define MEM_ALIGNMENT        VIT_MODEL_ALIGN_BYTES
#define ALLOC_OFFSET         ((PL_UINTPTR) (MEM_ALIGNMENT-1))
#define ALLOC_MASK           ((PL_UINTPTR)~ALLOC_OFFSET)
#define ALLOC_ALIGN(ptr)     (((PL_UINTPTR)ptr + ALLOC_OFFSET)&ALLOC_MASK)

    VIT_Model_File_Bin = fopen(VIT_Model_Binary_File_Name, "rb");
    printf("Testing with Model in Binary format : \n");

    if (VIT_Model_File_Bin != 0)
    {
        // Look for file size
        VIT_Model_Size = fseek(VIT_Model_File_Bin, 0L, SEEK_END);
        VIT_Model_Size = ftell(VIT_Model_File_Bin);
        rewind(VIT_Model_File_Bin); // go back to the beginning of the file

        // Allocate memory for VIT_Model_Bin
        VIT_Model_Bin_Ori = malloc(VIT_Model_Size+ ALLOC_OFFSET);
        VIT_Model_Bin = (PL_UINT8*)ALLOC_ALIGN(VIT_Model_Bin_Ori);  //Byte alignment
        if (VIT_Model_Bin == NULL)
        {
            printf("error in VIT_Model_Bin allocation\n");
            exit(1);
        }

        // Read model
        fread((void*)VIT_Model_Bin, 1, VIT_Model_Size, VIT_Model_File_Bin);
        fclose(VIT_Model_File_Bin);
    }
    else {
        printf("Failed to access %s\n", VIT_Model_Binary_File_Name);
        exit(1);
    }
    //succeed in copying Model from file to Internal buffer
    VIT_Model = VIT_Model_Bin;
#endif // VIT_MODEL_FILE_BIN

  pid_t tid = syscall(SYS_gettid);  
  LOG("Main tid %d\n", tid);


  VIT_run_thread();

  /*
   * VIT Set Model
   */
  status = VIT_SetModel(VIT_Model, VIT_MODEL_IN_SLOW_MEM);
  CHECK(status, "VIT_SetModel");

  INFO("Model size %zu Bytes\n", VIT_Model_Size);

  /*
   * VIT Get Model Info
   */
  VIT_ModelInfo_st Model_Info;
  status = VIT_GetModelInfo(&Model_Info);
  CHECK(status, "VIT_GetModelInfo");

  INFO("VIT Model info \n");
  INFO("  VIT Model Release = 0x%04x\n", Model_Info.VIT_Model_Release);
  if (Model_Info.pLanguage != PL_NULL)
  {
    INFO("  Language supported : %s \n", Model_Info.pLanguage);
  }

  INFO("  Number of WakeWords supported : %d \n", Model_Info.NbOfWakeWords);
#if defined(VOICE_COMMAND)
  INFO("  Number of Commands  supported : %d \n", Model_Info.NbOfVoiceCmds);
#elif defined(SPEECH_TO_INTENT)
  INFO(" Number of couple intent - slot tag supported : %d \n", Model_Info.NbOfIntentSlotTag);
  INFO(" Number of words supported : %d \n", Model_Info.NbOfWords);
#endif
  if (!Model_Info.WW_VoiceCmds_Strings)
  {
    LOG("VIT_Model does not integrate WakeWord and Voice Commands strings\n");
  }
  else
  {
    const char* ptr;

    INFO("\nVIT_Model integrates WakeWord and Voice Commands strings\n");
    LOG("WakeWord supported : \n");
    ptr = Model_Info.pWakeWord_List;
    if (ptr != PL_NULL)
    {
      for (PL_UINT16 i = 0; i < Model_Info.NbOfWakeWords; i++)
      {
        LOG("   '%s' \n", ptr);
        ptr += strlen(ptr) + 1;  // to consider NULL char
      }
    }
#if defined(SPEECH_TO_INTENT)
    LOG("\nIntent supported : \n");
    const char *ptr_intent, *ptr_slot, *ptr_words;
    LOG("\n 2-uplet Intent - Slot Tag supported : \n");
    LOG(" [Intent] {Slot Tag} \n");
    ptr_intent = Model_Info.pIntentSlotTag_List;
    ptr_slot = ptr_intent + strlen(ptr_intent) + 1;
    if (ptr_intent != PL_NULL)
    {
        for (PL_UINT16 i = 0; i < (Model_Info.NbOfIntentSlotTag); i++)
        {
            LOG(" [%s] {%s} \n", ptr_intent, ptr_slot);
            ptr_intent = ptr_intent + (strlen(ptr_intent) + 1 + strlen(ptr_slot) + 1);  // to consider NULL char
            ptr_slot = ptr_slot + (strlen(ptr_intent) + 1 + strlen(ptr_slot) + 1);
        }
    }
#else  // Voice Commands case
    LOG("\nVoice commands supported : \n");
    ptr = Model_Info.pVoiceCmds_List;
    if (ptr != PL_NULL)
    {
      for (PL_UINT16 i = 0; i < Model_Info.NbOfVoiceCmds; i++)
      {
        LOG("   '%s' \n", ptr);
        ptr += strlen(ptr) + 1;  // to consider NULL char
      }
    }
#endif
  }
  if (show_commands) {
    return 0;
  }

  // Get Lib Info
  VIT_LibInfo_st Lib_Info;
  status = VIT_GetLibInfo(&Lib_Info);
  CHECK(status, "VIT_GetLibInfo");

  // VIT get memory table
  status = VIT_GetMemoryTable(PL_NULL, &memorytable, &instparams);
  CHECK(status, "VIT_GetMemoryTable");

  // Set up memory
  VIT_SetupMemoryRegion(&memorytable);

  // Get handle
  status = VIT_GetInstanceHandle(&handle, &memorytable, &instparams);
  CHECK(status, "VIT_GetInstanceHandle");

  // Reset Instance
  status = VIT_ResetInstance(handle);
  CHECK(status, "VIT_ResetInstance");

  // Set VIT control parameters
#ifdef SPEECH_TO_INTENT
  controlparams.OperatingMode = VIT_WAKEWORD_ENABLE | VIT_SPEECHTOINTENT_ENABLE;
#else
  controlparams.OperatingMode = VIT_WAKEWORD_ENABLE | VIT_VOICECMD_ENABLE;
#endif
  controlparams.Feature_LowRes = PL_FALSE;
  controlparams.Command_Time_Span  = VIT_COMMAND_TIME_SPAN; // in second


  // Apply VIT Control Parameters
  status = VIT_SetControlParameters(handle, &controlparams);
  CHECK(status, "VIT_SetControlParameters");

  PL_INT32 frame_cnt = 0;

  LOG("VIT example started!\n");
  if (record)
  {
    if (!out_name)
      out_name = DEFAULT_OUT_NAME;
    remove(out_name);
    if ((fd = open(out_name, O_WRONLY | O_CREAT, 0644)) == -1)
    {
      perror(out_name);
      exit(EXIT_FAILURE);
    }
    LOG("\nRecording to %s\n\n", out_name);
  }

  buffer_size = g_buffer_frames * snd_pcm_format_width(g_format) / 8 ;
  buffer = malloc(buffer_size);
  LOG("Buffer allocated %d \n", buffer_size);

  for (int i = 0; i < g_iterations; ++i)
  {
    if ((err = snd_pcm_readi(g_capture_handle, buffer, g_buffer_frames)) != g_buffer_frames)
    {
      ERROR("read from audio interface failed (%d %s), trying to recover\n",
          err, snd_strerror(err));
      if ((err = snd_pcm_recover(g_capture_handle, err, silent)))
      {
        ERROR("fail to recover pcm read (%d, %s), retry (%d)\n", err, snd_strerror(err), --retry);
        if (!retry)
        {
          break;
        }
      }
      else
      {
        LOG("pcm read recover success!\n");
        retry = RECOVER_RETRY_COUNT;
      }

    }
    if (record)
    {
      if (write(fd, buffer, buffer_size) != buffer_size)
      {
        perror(out_name);
        exit(EXIT_FAILURE);
      }
    }

    inputbuffer = (PL_INT16 *)buffer;
    status = VIT_Process(handle, (void*)inputbuffer, &VIT_DetectionResults);
    CHECK(status, "VIT_Process");

    VIT_StatusParams_st        VIT_StatusParams_Buffer;
    VIT_GetStatusParameters(handle, &VIT_StatusParams_Buffer,
        sizeof(VIT_StatusParams_Buffer));


    static PL_BOOL VAD_DETECTION_ON = PL_FALSE;
    if (VIT_StatusParams_Buffer.LPVAD_EventDetected)
    {
      if (!VAD_DETECTION_ON)
      {
        LOG("%d VAD DETECTION \n", frame_cnt);
      }
      VAD_DETECTION_ON = PL_TRUE;
    }
    else {
      if (VAD_DETECTION_ON)
      {
        LOG(" VAD NO DETECTION \n");
      }
      VAD_DETECTION_ON = PL_FALSE;
    }

    if (VIT_DetectionResults == VIT_WW_DETECTED)
    {
      // Retrieve id of the Wakeword detected
      // String of the WakeWord can also be retrieved (when WW and CMDs strings
      // are integrated in Model)
      status = VIT_GetWakeWordFound(handle, &wakeWord);
      if (status != VIT_SUCCESS)
      {
        ERROR("VIT_GetWakeWordFound error: %d\r\n", status);
        break;
      }
      else
      {
        LOG(" - Wakeword detected %d", wakeWord.Id);

        // Retrieve WW Name: OPTIONAL
        // Check first if WW string is present
        if (wakeWord.pName != PL_NULL)
        {
          LOG(" %s\n", wakeWord.pName);
        }
        else
        {
          LOG("\n");
        }
      }
    }
#if defined(SPEECH_TO_INTENT)
    else if (VIT_DetectionResults == VIT_INTENT_DETECTED)
    {
        status = VIT_GetIntentFound(handle, &Intent);
        if (status != VIT_SUCCESS)
        {
            ERROR("VIT_GetIntentFound error: %d\r\n", status);
            break;
        }
        else
        {
            if ( Intent.Slot_Tag_count !=0 )
            {
                for (PL_INT16 i=(Intent.Slot_Tag_count-1); i>=0; i--)
                {
                    LOG("Intent:                        %s\n", Intent.pIntent[i]);
                    LOG("Slot Tag:                           %s\n", Intent.pSlot_Tag[i]);
                    for (PL_INT16 j=(Intent.Slot_Tag_Value_count[i]-1); j>=0; j--)
                    {
                        LOG("Slot Tag value:                     %s\n", Intent.pSlot_Tag_Value[(i*MAX_NUMBER_WORDS_PER_SLOT_TAG_VALUE)+j]);
                    }
                }
                LOG("\n");
            }
            else
            {
                LOG("No Intent detected \n");
            }
        }
    }
#else  // Voice commands case
    else if (VIT_DetectionResults == VIT_VC_DETECTED)
    {
      // Retrieve id of the Voice Command detected
      // String of the Command can also be retrieved (when WW and CMDs strings
      // are integrated in Model)
      status = VIT_GetVoiceCommandFound(handle, &voiceCommand);
      if (status != VIT_SUCCESS)
      {
        ERROR("VIT_GetVoiceCommandFound error: %d\r\n", status);
        break;
      }
      else
      {
        LOG(" - Voice Command detected %d", voiceCommand.Id);

        VIT_send_cmd(voiceCommand.Id);

        // Retrieve CMD Name: OPTIONAL
        // Check first if CMD string is present
        if (voiceCommand.pName != PL_NULL)
        {
          LOG(" %s\n", voiceCommand.pName);
        }
        else
        {
          LOG("\n");
        }
      }
    }
#endif

    frame_cnt++;
  }

  if (fd > 1)
  {
    close(fd);
    fd = -1;
  }

  free(VIT_Model_Bin_Ori);
  INFO("VIT_Model_Bin_Ori freed\n");
  free(buffer);
  INFO("buffer freed\n");
  snd_pcm_close(g_capture_handle);
  INFO("audio interface closed\n");

  VIT_stop_thread();
  LOG("VIT example finished!\n");

error:
  return status;
}
