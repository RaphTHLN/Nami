// Custom Catch2 main: JUCE must be initialised (MessageManager etc.) for the
// whole run and torn down before static destructors run.
#include <catch2/catch_session.hpp>
#include <juce_events/juce_events.h>

int main(int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    return Catch::Session().run(argc, argv);
}
