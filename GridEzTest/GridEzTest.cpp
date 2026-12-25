#include "Test1.h"

GUI_APP_MAIN
{
	// GridEz needs the native GUI initialized before the tests create controls.
	Upp::String program = Upp::GetExeFilePath();
	Upp::Vector<const char *> argv;
	argv.Add(program.Begin());
	for(const auto& arg : Upp::CommandLine())
		argv.Add(arg.Begin());
	int argc = argv.GetCount();
	argv.Add(nullptr);
	testing::InitGoogleTest(&argc, const_cast<char **>(argv.Begin()));
	Upp::SetExitCode(RUN_ALL_TESTS());
}
