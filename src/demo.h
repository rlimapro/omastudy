#pragma once

class Backend;
class FixedClock;

// Made-up study history, for screenshots and for looking at the screens
// without touching anybody's data.
void fillDemo(Backend &backend, FixedClock &clock, const char *scene);
