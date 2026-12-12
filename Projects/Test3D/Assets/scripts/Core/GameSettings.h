#pragma once

namespace Test3D
{
	struct GameSettings
	{
		float MouseSensitivity = 0.0022f; // radians per pixel
		bool InvertY = false;

		static GameSettings& Get()
		{
			static GameSettings s_Instance;
			return s_Instance;
		}
	};
}