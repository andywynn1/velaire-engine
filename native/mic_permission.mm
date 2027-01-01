#include "mic_permission.hpp"

#import <AVFoundation/AVFoundation.h>

#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace velaire {

void ask_for_microphone() {
  AVAuthorizationStatus status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
  if (status == AVAuthorizationStatusNotDetermined) {
    std::fprintf(stderr, "macOS will ask to use the microphone. Press Allow.\n");
    const dispatch_semaphore_t answered = dispatch_semaphore_create(0);
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio
                             completionHandler:^(BOOL) {
                               dispatch_semaphore_signal(answered);
                             }];
    dispatch_semaphore_wait(answered, DISPATCH_TIME_FOREVER);
    status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
  }
  if (status == AVAuthorizationStatusAuthorized) return;

  // The permission belongs to the app that runs this program, not to the program.
  const char* program = std::getenv("TERM_PROGRAM");
  std::string app = program != nullptr ? program : "the app you ran this from";
  if (app == "Apple_Terminal") app = "Terminal";
  throw std::runtime_error("The microphone is not allowed. Allow " + app + " under System Settings, "
                           "Privacy & Security, Microphone, then run it again");
}

}  // namespace velaire
