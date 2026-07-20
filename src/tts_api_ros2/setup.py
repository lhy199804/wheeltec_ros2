from setuptools import find_packages, setup

package_name = "tts_api"

setup(
    name=package_name,
    version="0.0.0",
    packages=find_packages(exclude=["test"]),
    data_files=[
        ("share/ament_index/resource_index/packages", [f"resource/{package_name}"]),
        (f"share/{package_name}", ["package.xml"]),
        (f"share/{package_name}/config", ["config/tts_params.yaml"]),
        (f"share/{package_name}/launch", ["launch/tts_make.launch.py"]),
    ],
    install_requires=["setuptools"],
    zip_safe=True,
    maintainer="wheeltec",
    maintainer_email="wheeltec@todo.todo",
    description="ROS2 在线语音合成功能包（讯飞 API）",
    license="Apache-2.0",
    tests_require=["pytest"],
    entry_points={
        "console_scripts": [
            "tts_node = tts_api.tts_node:main",
        ],
    },
)
