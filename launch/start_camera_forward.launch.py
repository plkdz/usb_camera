# 保存为：camera_usb_cam_forward.launch.py

from launch import LaunchDescription
from launch.actions import ExecuteProcess
from launch_ros.actions import Node

def generate_launch_description():
  # 与脚本一致的 GStreamer 管道
  pipeline = '''v4l2src device=/dev/video0 ! image/jpeg,width=2592,height=1944,framerate=20/1 ! tee name=t \
t. ! queue ! nvv4l2decoder mjpeg=1 ! nvvidconv flip-method=0 ! video/x-raw(memory:NVMM),format=NV12,width=1280,height=960 ! nvv4l2h264enc bitrate=1000000 preset-level=1 insert-sps-pps=true maxperf-enable=1 ! h264parse ! rtph264pay ! udpsink host=192.168.144.100 port=5000 sync=false async=false \
t. ! queue ! nvv4l2decoder mjpeg=1 ! nvvidconv flip-method=0 ! video/x-raw,format=BGRx,width=320,height=240 ! appsink emit-signals=true drop=true max-buffers=1 \
t. ! queue ! nvv4l2decoder mjpeg=1 ! nvvidconv flip-method=0 ! video/x-raw(memory:NVMM),format=NV12,width=640,height=480 ! nvv4l2h264enc bitrate=1500000 insert-sps-pps=true ! h264parse config-interval=1 ! rtph264pay config-interval=1 pt=96 mtu=1400 ! udpsink host=127.0.0.1 port=5001 sync=false async=false'''

  return LaunchDescription([
    # v4l2-ctl 预设（自动模式）
    ExecuteProcess(cmd=["v4l2-ctl -d /dev/video0 --set-ctrl=auto_exposure=3"], shell=True),
    ExecuteProcess(cmd=["v4l2-ctl -d /dev/video0 --set-ctrl=gain=0"],        shell=True),
    ExecuteProcess(cmd=["v4l2-ctl -d /dev/video0 --set-ctrl=gamma=50"],       shell=True),
    ExecuteProcess(cmd=["v4l2-ctl -d /dev/video0 --set-ctrl=saturation=100"], shell=True),

    # 等价于：
    # ros2 run camera usb_cam_forward --ros-args \
    #   -p CONFIG:="$pipeline" -p show_video:=false -p fps:=30.0
    Node(
      package='camera',
      executable='usb_cam_forward',
      name='usb_cam_forward',
      output='screen',
      parameters=[
        {'CONFIG': pipeline},
        {'show_video': False},
        {'fps': 30.0},
      ],
    ),
  ])
